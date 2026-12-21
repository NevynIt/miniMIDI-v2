#include "stock.hpp"

namespace stock {
using namespace patchbay;
namespace usb = bridge::inventory;

bool Wire::track(unsigned source, const Event &e) {
  Byte ch = e.status & 15;
  if (e.attack()) {
    if (count == std::size(keys))
      return false;
    keys[count++] = {Byte(source), ch, e.a};
  } else if (e.release()) {
    for (unsigned i = 0; i < count; ++i) {
      auto k = keys[i];
      if (k.src == source && k.ch == ch && k.note == e.a) {
        keys[i] = keys[--count];
        break;
      }
    }
  } else if ((e.status >> 4) == 11) {
    if (e.a == 64)
      pedal[ch] = e.b >= 64 ? source + 1 : 0;
    if (e.a == 120 || e.a == 123)
      count = std::remove_if(keys, keys + count,
                             [=](Press p) { return p.ch == ch; }) -
              keys;
  }
  return true;
}

Rig::Rig(Hub &inventory, Setup performance, Deliver send, void *ctx)
    : hub(inventory), setup(performance), deliver(send), context(ctx),
      muted(setup.recall == Setup::Saved && setup.mute) {
  // The host's receive and transmit sides are independent. OUT does not
  // automatically become IN. No USB polling or audio driver in the graph.
  auto rx = graph.node(), tx = graph.node();
  for (auto &in : input)
    in.port = graph.port(rx, Side::source, Kind::midi, "USB IN");
  for (auto &out : output)
    out.port = graph.port(tx, Side::sink, Kind::midi, "USB OUT");
  auto bank = graph.node(
      [](void *self, Engine &) { static_cast<Rig *>(self)->render(); }, this);
  local = graph.port(bank, Side::sink, Kind::midi, "Soft Keys");
  audio = graph.port(bank, Side::source, Kind::audio, "Mono");
  monitor = graph.port(graph.node(), Side::sink, Kind::audio, "Digital sink");
}

State Rig::state(unsigned s, unsigned d) const {
  return graph.state({input[s].port, d == Local ? local : output[d].port});
}

bool Rig::attach(unsigned slot, uint32_t id) {
  auto *node = hub.find(id);
  if (!node || slot >= Devices || epoch[slot] ||
      std::find(epoch, epoch + Devices, id) != epoch + Devices)
    return false;
  unsigned wanted = 0;
  for (unsigned s = 0; s < Sources; ++s)
    wanted |= setup.mask(s);
  unsigned out = setup.recall == Setup::Saved ? setup.outCable[slot] : 0;
  // Match by logical role and MIDI cable. The supplied epoch selects the
  // physical interface. Absent saved options never fall back to cable zero.
  for (unsigned i = 0; i < node->count; ++i) {
    const auto &o = node->options[i];
    unsigned s = first[slot] + o.cable;
    Endpoint *ep = nullptr;
    if (o.kind == usb::Kind::MidiIn && s < first[slot + 1] && setup.mask(s))
      ep = &input[s];
    if (o.kind == usb::Kind::MidiOut && (wanted & (1u << slot)) &&
        o.cable == out)
      ep = &output[slot];
    if (ep && (ep->lease || hub.open(id, i, ep->lease) != usb::Result::Ok)) {
      // Roll back our streams alone. Discovery belongs to the USB host.
      for (unsigned j = first[slot]; j < first[slot + 1]; ++j) {
        if (input[j].lease)
          hub.close(input[j].lease);
        input[j].lease = 0;
      }
      if (output[slot].lease)
        hub.close(output[slot].lease);
      output[slot].lease = 0;
      return false;
    }
  }
  epoch[slot] = id;
  dirty = true;
  if (output[slot].lease)
    clear(slot, Sources, Why::Rejoin);
  return true;
}

// The physical endpoint has gone away. Forget that player's local state
// and close only their outstanding notes on the still-connected peers.
// The missing OUT retains a debt until the host identifies the same peer.
bool Rig::detach(unsigned slot) {
  if (slot >= Devices || !epoch[slot])
    return false;
  hub.detach(epoch[slot]);
  epoch[slot] = 0;
  output[slot].lease = 0;
  for (unsigned s = first[slot]; s < first[slot + 1]; ++s) {
    input[s].lease = 0;
    keys.apply({0, dsp::Event::Disconnect, int(s + 1), 0});
    for (unsigned d = 0; d < Devices; ++d)
      if (output[d].lease)
        clear(d, s, Why::Unplug);
  }
  dirty = true;
  return true;
}

void Rig::clear(unsigned dest, unsigned owner, Why why) {
  Wire &w = wires[dest];
  Byte cableOut = setup.recall == Setup::Saved ? setup.outCable[dest] : 0;
  for (unsigned i = 0; i < w.count;) {
    auto p = w.keys[i];
    if (owner == Sources || owner == p.src) {
      deliver(context, dest, p.src, {0, Byte(0x80 | p.ch), p.note, 0, cableOut},
              why);
      w.keys[i] = w.keys[--w.count];
    } else {
      ++i;
    }
  }
  for (unsigned ch = 0; ch < 16; ++ch) {
    auto &source = w.pedal[ch];
    if (source && (owner == Sources || owner + 1 == source)) {
      deliver(context, dest, source - 1, {0, Byte(0xb0 | ch), 64, 0, cableOut},
              why);
      source = 0;
    }
  }
}

bool Rig::begin(unsigned frames) {
  received = 0;
  if (dirty) {
    auto &w = graph.edit();
    if (!graph.stats().revision) {
      w.set({audio, monitor}, true);
      for (unsigned s = 0; s < Sources; ++s)
        for (unsigned d = 0; d <= Local; ++d)
          if (setup.mask(s) & (1u << d))
            w.set({input[s].port, d == Local ? local : output[d].port}, true);
    }
    for (auto &in : input)
      w.online(in.port, in.lease != 0);
    for (auto &out : output)
      w.online(out.port, out.lease != 0);
    if (graph.submit() != Error::ok)
      return false;
    dirty = false;
  }
  return graph.begin(frames) == Error::ok;
}

bool Rig::receive(unsigned s, uint32_t lease, Packet p, Byte offset) {
  if (s >= Sources || !lease || offset >= graph.frames() || !bridge::voice(p) ||
      (p.header >> 4) != cable(s) || lease != input[s].lease ||
      !hub.complete(lease, 1))
    return false;
  if (graph.muted())
    return true;
  if (++received > maxEvents) {
    ++overloads;
    panic();
    return false;
  }
  return graph.send(input[s].port,
                    {offset, p.status, p.a, p.b, Byte(cable(s))}) == Error::ok;
}

void Rig::render() {
  const auto &events = graph.block(local);
  // Arm newlib uses long for int32_t. Soft Keys renders into int.
  static_assert(sizeof(int) == 4);
  int pcm[maxFrames];
  unsigned pos = 0;
  for (unsigned i = 0; i < events.count; ++i) {
    auto e = events.events[i];
    unsigned s = e.origin - input[0].port;
    if (pos < e.offset) {
      keys.render({pcm + pos, e.offset - pos}, {});
      pos = e.offset;
    }
    deliver(context, Local, s, e, Why::Music);
    int status = e.status >> 4;
    if (status == 8 || status == 9 || status == 11) {
      using E = dsp::Event;
      int kind = status == 8 ? E::Off : status == 9 ? E::On : E::CC;
      keys.apply({0, kind, int(s + 1), (e.status & 15) + 1, e.a, e.b});
    }
  }
  keys.render({pcm + pos, graph.frames() - pos}, {});
  if (!muted)
    std::copy_n(pcm, graph.frames(), graph.block(audio).pcm);
}

bool Rig::finish() {
  if (graph.run() != Error::ok)
    return false;
  for (unsigned d = 0; d < Devices; ++d) {
    const auto &events = graph.block(output[d].port);
    for (unsigned i = 0; i < events.count; ++i) {
      Event e = events.events[i];
      unsigned s = e.origin - input[0].port;
      if (!wires[d].track(s, e)) {
        ++overloads;
        panic();
        return false;
      }
      e.cable = setup.recall == Setup::Saved ? setup.outCable[d] : 0;
      deliver(context, d, s, e, Why::Music);
    }
  }
  return true;
}

void Rig::panic() {
  graph.panic();
  keys.reset();
  for (unsigned d = 0; d < Devices; ++d)
    if (output[d].lease)
      clear(d, Sources, Why::Panic);
}
} // namespace stock
