#include "bridge.hpp"

namespace unison {
namespace {
// The gain pair has an exact integer inverse. An unintended extra cable,
// a late gain change or a voice retrigger all fail a sample comparison.
void drive(void *, Block &b, unsigned frames, Parameter factor) {
  for (unsigned i = 0; i < frames; ++i)
    b.pcm[i] *= factor;
}
void fader(void *, Block &b, unsigned frames, Parameter divisor) {
  for (unsigned i = 0; i < frames; ++i)
    b.pcm[i] /= divisor;
}
void require(Error status) {
  if (status != Error::ok)
    __builtin_trap(); // hard-coded fixture topology must fit at construction
}
} // namespace

Bridge::Bridge(Engine &engine, Ingress *order) : e(engine), ingress(order) {
  const Id inputs = e.node();
  const Id synth = e.node([](void *ctx, Engine &) { static_cast<Bridge *>(ctx)->receive(); }, this);
  const Id strip = e.node(
      [](void *ctx, Engine &engine) {
        auto &r = *static_cast<Bridge *>(ctx);
        for (unsigned i = 0; i < Frames; ++i)
          engine.block(r.sum).pcm[i] =
              engine.block(r.group.bus[0]).pcm[i] + engine.block(r.group.bus[1]).pcm[i];
      },
      this);
  players[0] = e.port(inputs, Side::source, Kind::midi, "PC 1");
  players[1] = e.port(inputs, Side::source, Kind::midi, "PC 2");
  late[0] = e.port(inputs, Side::source, Kind::midi, "USB in flight");
  late[1] = e.port(inputs, Side::source, Kind::midi, "TDM in flight");
  group = {players[0],
           e.port(synth, Side::source, Kind::audio, "C"),
           {e.port(synth, Side::sink, Kind::midi, "C via USB"),
            e.port(synth, Side::sink, Kind::midi, "C via TDM")},
           {e.port(strip, Side::sink, Kind::audio, "USB return"),
            e.port(strip, Side::sink, Kind::audio, "TDM return")}};
  sum = e.port(strip, Side::source, Kind::audio, "C strip");
  bed = e.port(inputs, Side::source, Kind::audio, "Switchback");
  main = e.port(e.node(), Side::sink, Kind::audio, "Main");

  auto &w = e.edit();
  require(stage(w, 0, false));
  require(w.set({players[1], group.guest[1]}, true));
  for (unsigned i : {0, 1})
    require(w.set({late[i], group.guest[i]}, true));
  require(w.set({sum, main}, true));
  require(w.set({bed, main}, true));
  require(e.submit());
  receiver.ports[0].path = r48::USB;
  receiver.ports[1].path = r48::TDM;
  e.emergency(quiet, this);
}

Error Bridge::stage(Wiring &w, unsigned to, bool boosted) {
  const Parameter scale = boosted ? 2 : 1;
  auto err = group.stage(w, {Kind::audio, drive, nullptr, scale}, to);
  if (err != Error::ok)
    return err;
  // R06's two cables and source insert share a single publication with the strip fader.
  for (Id p : group.bus) {
    w.chains[p] = {};
    if (p == group.bus[to]) {
      err = w.chains[p].add({Kind::audio, fader, nullptr, scale});
      if (err != Error::ok)
        return err;
    }
  }
  return Error::ok;
}

void Bridge::quiet(void *ctx) {
  auto &r = *static_cast<Bridge *>(ctx);
  r.receiver.panic(r.piano);
  r.deliverAt = 0;
  if (r.ingress)
    r.ingress->reset();
}

Error Bridge::edit(Edit change) {
  if (change == Edit::None)
    return Error::ok;
  if (change == Edit::Panic) {
    e.panic();
    return Error::ok;
  }
  if (change == Edit::Resume) {
    e.resume();
    receiver.resume();
    return Error::ok;
  }
  auto &w = e.edit();
  Error status;
  if (change == Edit::Attach || change == Edit::Detach) {
    status = w.online(players[0], change == Edit::Attach);
  } else {
    unsigned to = change == Edit::Move ? 1 : change == Edit::Back ? 0 : side();
    if (change == Edit::Reject)
      to = 1 - to;
    status = stage(w, to, change == Edit::Boost || change == Edit::Move);
    if (status == Error::ok && change == Edit::Reject)
      w.chains[group.bus[to]].fx[0].kind = Kind::midi; // deliberately invalid mixer leg
  }
  return status == Error::ok ? e.submit() : status;
}

Error Bridge::begin(uint32_t slot, const AudioValue *backing) {
  auto err = e.begin(Frames);
  if (err != Error::ok)
    return err;
  now = slot;
  used = 0;
  malformed = false;
  // Derive the link from the activated graph, never a request or management grant alone.
  for (unsigned src : {0, 1}) {
    const unsigned path = src == 0 ? side() : 1;
    auto state = e.state({players[src], group.guest[path]});
    const auto previous = receiver.ports[src];
    // A matrix cut creates no endpoint event. Only an actual unplug
    // invalidates this source's voices and any pending handover.
    if (e.active().absent[players[src]])
      receiver.route(src, r48::Disconnected, piano);
    else if (state == State::live)
      receiver.route(src, path ? r48::TDM : r48::USB, piano);
    if (ingress)
      ingress->start(*this, slot, src, previous);
  }
  if (backing) {
    err = e.audio(bed, backing, e.active().generation[bed]);
    if (err != Error::ok)
      return err;
  }
  if (deliverAt && slot >= deliverAt) {
    deliverAt = 0;
    return send(Input::Arrival, delayed);
  }
  return Error::ok;
}

Error Bridge::send(Input op, r48::Packet packet, uint32_t due) {
  if (used == MaxPackets)
    return Error::capacity;
  if (packet.source >= 2 || packet.path < r48::USB || packet.path > r48::TDM)
    return Error::port;
  if (op == Input::Queue && (!due || due <= now || deliverAt))
    return Error::busy;
  // An old in-flight packet enters at the receiving link. A new performance
  // event travels down its actual cable. Never retag an in-flight packet.
  Id origin = op == Input::Arrival ? late[packet.path - 1] : players[packet.source];
  auto err = e.send(origin, {0, packet.status, packet.key, packet.value});
  if (err != Error::ok)
    return err;
  packets[used++] = {packet, op, origin, false, {r48::Muted, 0}};
  if (op == Input::Queue && !receiver.paused)
    deliverAt = due;
  return Error::ok;
}

unsigned Bridge::gates(bool pressed) const {
  unsigned mask = 0;
  for (const auto &v : receiver.voices)
    if (v.velocity && (!pressed || v.down))
      mask |= 1u << v.source;
  return mask;
}

uint32_t Bridge::accept(const r48::Packet &m) {
  auto result = receiver.receive(m, piano);
  attacks += result == r48::Attack;
  releases += result == r48::Release;
  return result;
}

void Bridge::receive() {
  // Side metadata is scoped to one 32-frame window. Match each received
  // event to its origin FIFO, then visit simultaneous inputs in caller order.
  for (unsigned path : {0, 1}) {
    const auto &b = e.block(group.guest[path]);
    for (unsigned i = 0; i < b.count; ++i) {
      auto m = b.events[i];
      unsigned j = 0;
      while (j < used && (packets[j].seen || packets[j].origin != m.origin))
        ++j;
      if (j == used) {
        malformed = true;
        return;
      }
      auto &r = packets[j];
      r.seen = true;
      auto &p = r.packet;
      if (p.path != path + 1) {
        malformed = true;
        return;
      }
      p.status = m.status;
      p.key = m.a;
      p.value = m.b;
    }
  }
  for (unsigned j = 0; j < used; ++j) {
    auto &r = packets[j];
    if (!r.seen) {
      malformed = true;
      return;
    }
    uint32_t result;
    if (r.op == Input::Drop) {
      result = r48::Dropped;
    } else if (r.op == Input::Queue) {
      delayed = r.packet;
      result = Queued;
    } else {
      result = ingress ? ingress->receive(*this, r.packet) : accept(r.packet);
    }
    stales += result == r48::Stale;
    duplicates += result == r48::Duplicate;
    r.out = {result, gates()};
  }
  if (ingress)
    ingress->finish(*this);
  auto &sound = e.block(group.fx);
  for (unsigned i = 0; i < Frames; ++i)
    sound.pcm[i] = piano.next();
}

Error Bridge::render() {
  auto err = e.run();
  return malformed ? Error::port : err;
}
} // namespace unison
