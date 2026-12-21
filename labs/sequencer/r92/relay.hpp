#pragma once
#include "patchbay/engine.hpp"
#include "score.hpp"
#include <algorithm>
#include <new>

// A single-owner rehearsal of the firmware boundary. The patchbay alone owns
// connections. Nothing here opens a physical endpoint or a playback device.
namespace relay {
using Recorder = mini::Memory<128>;
using Phrase = mini::Phrase<128>;
struct Config {
  // One bit per bar, least significant first. Extend the first and last
  // patches over the lead-in and the start of the following bar.
  unsigned mask[sources] = {15, 252, 0};
  unsigned width = 48;
  bool unplug = false, pressure = false;
  unsigned control = 0; // test only: 1 omit unpatched, 2 flood unpatched Dial
};
struct Counts {
  unsigned monitor[sources]{}, arrived[sources]{}, stale = 0, revisions = 0;
  unsigned digest = 2166136261u;
  void accepted(unsigned frame, mini::Midi m) {
    ++arrived[m.source];
    digest = (digest ^ frame) * 16777619u;
    unsigned word = unsigned(m.source) << 24 | unsigned(m.status) << 16 | unsigned(m.a) << 8 | m.b;
    digest = (digest ^ word) * 16777619u;
  }
};

// Consume only this sink's post-merge deliveries. Advance the real transport
// to each offset so any intervening downbeat precedes events on that frame.
// This fixture owns the sequencer clock. A shared graph can supply the same
// boundary and receive calls from its existing transport.
inline bool consume(const patchbay::Block &in, unsigned frames, mini::Sequencer &clock,
                    Recorder &memory, Counts &proof) {
  if (in.dropped) {
    memory.gap();
    return false;
  }
  unsigned pos = 0;
  for (unsigned i = 0; i < in.count; ++i) {
    const auto &ev = in.events[i];
    if (ev.offset < pos || ev.offset >= frames || ev.cable != 0 || ev.origin >= sources) {
      memory.gap();
      return false;
    }
    clock.advance(ev.offset - pos);
    pos = ev.offset;
    auto t = clock.transport();
    mini::Midi m{ev.status, ev.a, ev.b, ev.origin};
    if (!memory.receive(t.frame, t.position, m)) return false;
    proof.accepted(unsigned(t.frame), m);
  }
  clock.advance(frames - pos);
  return true;
}

struct Rig {
  patchbay::Engine patch;
  mini::Sequencer clock;
  Counts proof;
  patchbay::Id tap = patchbay::none, meter = patchbay::none;

  bool run(const Config &c, Recorder *memory) {
    using namespace patchbay;
    if (!c.width || c.width > maxFrames || c.control > 2 || (c.control == 2 && c.mask[Dial]))
      return false;
    for (unsigned i = 0; i < sources; ++i)
      if (c.mask[i] > 255 || patch.port(patch.node(), Side::source, Kind::midi, names[i]) != i)
        return false;
    meter = patch.port(patch.node(), Side::sink, Kind::midi, "Test counter");
    if (memory) {
      tap = patch.port(patch.node(), Side::sink, Kind::midi, Recorder::name);
      if (tap == none) return false;
      clock.attach({memory, nullptr, nullptr, nullptr, [](void *p, const mini::PlayedBar &b) {
                      static_cast<Recorder *>(p)->boundary(b);
                    }});
      memory->begin({0, 0, 0, bpm});
    }
    if (!clock.tempo(bpm)) return false;
    clock.play();

    unsigned next = 0, extra = 0;
    for (unsigned now = 0; now < ask;) {
      const unsigned index = now / bar;
      const unsigned bit = 1u << (index == 0 ? 0 : std::min(index - 1, 7u));
      if (now == 0 || (index >= 2 && index <= 8 && now % bar == 0)) {
        auto &w = patch.edit();
        bool changed = now == 0;
        for (Id i = 0; i < sources; ++i) {
          if (!now && w.set({i, meter}, true) != Error::ok) return false;
          if (!memory) continue;
          bool on = c.mask[i] & bit;
          if ((w.find({i, tap}) >= 0) != on) {
            changed = true;
            if (w.set({i, tap}, on) != Error::ok) return false;
          }
        }
        // Simulate Pads going offline in bar six. The cable remains pending.
        if (c.unplug && (index == 6 || index == 7)) {
          if (w.online(Pads, index == 7) != Error::ok) return false;
          changed = true;
        }
        if (changed && patch.submit() != Error::ok) return false;
      }
      // Split even irregular service windows at authored patch edits.
      const unsigned n = std::min({c.width, ask - now, bar - now % bar});
      if (patch.begin(n) != Error::ok) return false;
      while (next < score.size && score.events[next].at < now + n) {
        const auto &e = score.events[next++];
        if (e.pressure && !c.pressure) continue;
        auto m = e.midi;
        if (c.control == 1 && (!memory || !(c.mask[m.source] & bit))) continue;
        auto err = patch.send(m.source, {uint8_t(e.at - now), m.status, m.a, m.b});
        if (err == Error::stale && c.unplug && m.source == Pads && index == 6)
          ++proof.stale;
        else if (err != Error::ok)
          return false;
      }
      while (c.control == 2 && extra < 4096 && extra * 139 < now + n) {
        if (patch.send(Dial, {uint8_t(extra * 139 - now), 176, 75, uint8_t(extra % 128)}) != Error::ok)
          return false;
        ++extra;
      }
      if (patch.run() != Error::ok) return false;
      auto &b = patch.block(meter);
      for (unsigned i = 0; i < b.count; ++i)
        ++proof.monitor[b.events[i].origin];
      if (memory) {
        if (!consume(patch.block(tap), n, clock, *memory, proof)) return false;
      } else {
        clock.advance(n);
      }
      now += n;
    }
    proof.revisions = patch.stats().revision;
    return !patch.stats().dropped && next == score.size && clock.transport().frame == ask;
  }
};

// Run a fresh synthetic session without allocating a second engine or touching
// the last successful editable copy.
inline bool capture(Rig &r, const Config &c, Recorder *memory) {
  r.~Rig();
  new (&r) Rig;
  return r.run(c, memory);
}
} // namespace relay
