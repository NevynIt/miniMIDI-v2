// Digital-only harness for both the headless executable and the browser.
// Neither the score nor these simulated USB peers are part of stock::Rig.
#include "r79/fixtures.hpp"
#include "stock.hpp"
#include <new>
#ifdef NATIVE
#include <cstdio>
#define EXPORT(name)
#else
#define EXPORT(name) __attribute__((export_name(name)))
#endif

namespace {
using namespace stock;
using U = uint32_t;
constexpr unsigned Frames = patchbay::maxFrames;

// A powered external receiver sees exactly the outgoing MIDI. It has no
// source ID. Count matched presses FIFO and apply one pedal per channel.
struct Receiver {
  struct Note {
    Byte ch, key;
    bool pedal;
  };
  Note notes[96]{};
  unsigned n = 0, pedals = 0;
  bool apply(const Event &e) {
    Byte ch = e.status & 15;
    if (e.attack()) {
      if (n == std::size(notes))
        return false;
      notes[n++] = {ch, e.a, false};
    } else if (e.release()) {
      for (unsigned j = 0; j < n; ++j) {
        auto &v = notes[j];
        if (!v.pedal && v.ch == ch && v.key == e.a) {
          if (pedals & (1u << ch))
            v.pedal = true;
          else {
            std::move(notes + j + 1, notes + n, notes + j);
            --n;
          }
          break;
        }
      }
    } else if ((e.status >> 4) == 11) {
      if (e.a == 64) {
        if (e.b >= 64)
          pedals |= 1u << ch;
        else
          pedals &= ~(1u << ch);
      }
      n = std::remove_if(notes, notes + n,
                         [=](Note x) {
                           return x.ch == ch &&
                                  (e.a == 120 || e.a == 123 ||
                                   (x.pedal && e.a == 64 && e.b < 64));
                         }) -
          notes;
    }
    return true;
  }
};

// Predecoded performance data from the simulated boot selector.
Setup choose(unsigned preset) {
  switch (preset) {
  case 1:
    return {Setup::Saved, {4, 8}, {0, 0, 1}}; // split, second Studio cable
  case 2:
    return {Setup::Saved, {4, 4}}; // external only
  case 3:
    return {Setup::Saved, {}}; // empty is intentional
  case 4:
    return {Setup::Saved, {12, 12}, {}, true}; // layer, monitor muted
  case 5:
    return {Setup::Invalid, {4, 8}, {0, 0, 1}, true};
  default:
    return {};
  }
}

struct Row {
  U words, frame, width, preset, online, muted, panic, received, rejected, held,
      sustained, voices, owners, stage, stageHeld, stagePedals, peers, live,
      wanted, streams, pool, revision, drops, overloads, echoes, duplicates,
      missedCleanup, peak, rendered, stageCable, stageChannels, messages;
};
static_assert(sizeof(Row) == 32 * sizeof(U));
struct Log {
  Row head;
  int32_t pcm[Frames];
  U events[384][8];
};
U in[4 + 5 * patchbay::maxEvents];
Log out;
Hub hub;
Receiver sink[Devices];
uint32_t oldLease[Sources]{};
unsigned frame, preset, address;
bool omitCleanup, ok;
void record(void *, unsigned dest, unsigned src, const Event &e, Why why);
Rig rig(hub, {}, record, nullptr);

void record(void *, unsigned dest, unsigned src, const Event &e, Why why) {
  auto &h = out.head;
  if (why != Why::Music && omitCleanup) {
    ++h.missedCleanup;
    return;
  }
  if (dest < Devices) {
    if (!hub.complete(rig.output[dest].lease, 1) || !sink[dest].apply(e)) {
      ok = false;
      return;
    }
    if (device(src) == dest)
      ++h.echoes;
  }
  if (e.attack()) {
    // Repeated strikes from the player are legitimate. Only count deliveries
    // exceeding the matching input multiplicity at this particular sink.
    int spare = 0;
    for (unsigned i = 0; i < in[3]; ++i) {
      auto *p = in + 4 + 5 * i;
      spare += p[0] == src && p[1] == e.offset && p[2] == e.status &&
               p[3] == e.a && p[4] == e.b;
    }
    for (unsigned i = 0; i < h.messages; ++i) {
      auto *p = out.events[i];
      spare -= p[0] == dest && p[1] == src && p[2] == e.offset &&
               p[3] == e.status && p[4] == e.a && p[5] == e.b;
    }
    h.duplicates += spare <= 0;
  }
  if (h.messages == std::size(out.events)) {
    ok = false;
    return;
  }
  U data[] = {dest, src, e.offset, e.status, e.a, e.b, e.cable, U(why)};
  std::copy_n(data, 8, out.events[h.messages++]);
}

bool connect(unsigned d) {
  if (d >= Devices)
    return false;
  unsigned ids[] = {4, 5, 1};
  const auto &f = replay::fixtures[ids[d]];
  U epoch;
  // Reconnect on a different socket with a new address, same logical
  // instrument.
  auto path = replay::sockets[d + (oldLease[first[d]] ? 3 : 0)];
  auto status = hub.attach(path, 1 + d + 3 * (address++ % 40), f.vid, f.pid,
                           f.config, f.clock, epoch);
  return status == bridge::inventory::Result::Ok && rig.attach(d, epoch);
}

bool act(unsigned op, unsigned val) {
  switch (op) {
  case 0:
    return true;
  case 1:
    preset = val & 255;
    omitCleanup = val & 512;
    frame = address = 0;
    new (&hub) Hub{};
    new (&rig) Rig(hub, choose(preset), record, nullptr);
    for (auto &s : sink)
      s = {};
    std::fill_n(oldLease, Sources, 0);
    return !(val & 256) || (connect(A) && connect(B) && connect(Stage));
  case 2:
    return connect(val);
  case 3:
    if (val >= Devices)
      return false;
    for (unsigned i = first[val]; i < first[val + 1]; ++i)
      oldLease[i] = rig.input[i].lease;
    return rig.detach(val);
  case 4:
    rig.mute(val);
    return true;
  case 5:
    rig.panic();
    return true;
  case 6:
    rig.resume();
    return true;
  }
  return false;
}

bool process() {
  ok = true;
  auto &h = out.head;
  h = {};
  if (in[3] > patchbay::maxEvents || !act(in[0], in[1]) || !rig.begin(in[2]))
    return false;
  h.frame = frame;
  h.width = in[2];
  h.preset = preset;
  for (unsigned i = 0; i < in[3]; ++i) {
    auto *p = in + 4 + 5 * i;
    unsigned s = p[0] & 127;
    if (s >= Sources || p[1] >= h.width || p[2] > 255 || p[3] > 127 ||
        p[4] > 127)
      return false;
    auto lease = p[0] & 128 ? oldLease[s] : rig.input[s].lease;
    Packet pkt{Byte(cable(s) * 16 + (p[2] >> 4)), Byte(p[2]), Byte(p[3]),
               Byte(p[4])};
    if (rig.receive(s, lease, pkt, p[1]))
      ++h.received;
    else
      ++h.rejected;
  }
  if (!rig.finish() || !ok)
    return false;
  auto usage = hub.usage();
  for (unsigned d = 0; d < Devices; ++d)
    if (rig.epoch[d])
      h.online |= 1u << d;
  for (unsigned s = 0; s < Sources; ++s) {
    for (unsigned d = 0; d <= Local; ++d) {
      auto state = rig.state(s, d);
      if (state != patchbay::State::off)
        h.wanted |= 1u << (4 * s + d);
      if (state == patchbay::State::live)
        h.live |= 1u << (4 * s + d);
    }
  }
  h.muted = rig.isMuted();
  h.panic = rig.graph.muted();
  h.held = rig.keys.held;
  for (auto &v : rig.keys.voices) {
    h.sustained += v.sustained;
    if (v.stage && v.stage != starter::Voice::Tail)
      h.owners |= 1u << (v.route / 32 - 1);
  }
  h.voices = rig.keys.active();
  h.stage = sink[Stage].n;
  for (unsigned i = 0; i < h.stage; ++i) {
    h.stageHeld += !sink[Stage].notes[i].pedal;
    h.stageChannels |= 1u << sink[Stage].notes[i].ch;
  }
  h.stagePedals = sink[Stage].pedals;
  h.peers = sink[A].n + sink[B].n;
  h.streams = usage.streams;
  h.pool = usage.reserved;
  h.revision = rig.graph.stats().revision;
  h.drops = rig.graph.stats().dropped;
  h.overloads = rig.overloads;
  h.stageCable =
      rig.setup.recall == Setup::Saved ? rig.setup.outCable[Stage] : 0;
  for (unsigned i = 0; i < h.width; ++i) {
    auto v = rig.pcm()[i];
    out.pcm[i] = v;
    h.peak = std::max(h.peak, unsigned(std::abs(v)));
    h.rendered += v != 0;
  }
  frame += h.width;
  h.words = sizeof(Row) / 4 + Frames + h.messages * 8;
  std::fill(out.pcm + h.width, out.pcm + Frames, 0);
  return true;
}
} // namespace
extern "C" EXPORT("inputs") U *inputs() { return in; }
extern "C" EXPORT("step") Log *step() { return process() ? &out : nullptr; }

#ifdef NATIVE
int main() {
  while (std::fread(in, 4, 4, stdin) == 4) {
    if (in[3] > patchbay::maxEvents ||
        std::fread(in + 4, 20, in[3], stdin) != in[3] || !step() ||
        std::fwrite(&out, 4, out.head.words, stdout) != out.head.words)
      return 1;
  }
  return !std::feof(stdin);
}
#endif
