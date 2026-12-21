#pragma once
#include "starter.hpp"
#include <cstdlib>

namespace ref {
using namespace starter;
inline constexpr uint8_t Duo[] = {
#include "duo.inc"
};
inline constexpr uint8_t Eight[] = {
#include "eight.inc"
};
inline constexpr uint8_t Quiet[] = {
#include "quiet.inc"
};
enum Scene { Touch, Pedal, Chord, Unison, Steal, Short, Note, Count };
inline constexpr const char *names[] = {"touch", "pedal", "chord", "unison",
                                        "steal", "short", "note"};
constexpr int MaxFrames = 96000;

// Absolute 48 kHz frames. The callback also accepts a non-aligned final block.
struct Score {
  Event events[40]{};
  unsigned n = 0;
  int length = 28800, release = 14400;
  Score(int scene, int velocity = 127, int key = 69) {
    auto add = [&](int t, int kind, int source, int a, int b = 0) {
      events[n++] = {t, kind, source, 1, a, b};
    };
    auto on = [&](int t, int source, int note, int v) {
      add(t, Event::On, source, note, v);
    };
    auto off = [&](int t, int source, int note) {
      add(t, Event::Off, source, note);
    };
    if (scene == Touch) {
      length = MaxFrames;
      for (int i = 0; i < 4; i++) {
        int notes[] = {62, 65, 69, 72};
        int start = i * 21120;
        on(start, 1, notes[i], std::max(1, velocity * (i + 1) / 4));
        off(start + 11040, 1, notes[i]);
      }
      release = 74400;
    } else if (scene == Pedal) {
      length = 57600;
      add(0, Event::CC, 1, 64, 127);
      on(17, 1, 62, velocity);
      on(4860, 2, 62, velocity);
      off(9600, 1, 62);
      off(14431, 2, 62);
      on(25920, 2, 69, velocity);
      off(33120, 2, 69);
      add(release = 40320, Event::CC, 1, 64, 0);
    } else if (scene == Chord || scene == Unison || scene == Steal) {
      int notes[] = {38, 45, 50, 53, 57, 60, 64, 69};
      if (scene == Unison)
        std::fill_n(notes, 8, 69);
      for (int i = 0; i < 8; i++)
        on(0, 1 + i % 2, notes[i], velocity);
      if (scene == Steal) {
        on(6027, 1, notes[0], velocity);
        off(6101, 1, notes[0]); // Old release must leave the new D intact.
        off(7711, 2, notes[1]);
        on(8000, 2, 77, velocity);
      }
      for (int i = 0; i < 8; i++)
        off(release, 1 + i % 2, scene == Steal && i == 1 ? 77 : notes[i]);
    } else {
      on(0, 1, key, velocity);
      if (scene == Short)
        release = 233;
      off(release, 1, key);
    }
  }
  std::span<Event> window(int start, int count, unsigned &cursor,
                          Event *dst) const {
    int used = 0;
    while (cursor < n && events[cursor].frame < start + count) {
      dst[used] = events[cursor++];
      dst[used++].frame -= start;
    }
    return {dst, size_t(used)};
  }
};

struct RackKeys {
  dsp::Rack rack;
  explicit RackKeys(std::span<const uint8_t> bytes) {
    if (!rack.loadPackage(bytes))
      std::abort();
  }
  void render(std::span<int> out, std::span<const Event> list) {
    if (!rack.begin(int(out.size()), nullptr, list) || !rack.run())
      std::abort();
    std::fill(out.begin(), out.end(), 0);
    for (auto &p : rack.parts) {
      if (p.disabled)
        std::abort();
      // Even if DONE ran in this block, mix the prefix before it.
      auto *samples = p.vm->buffer(dsp::Output).data;
      for (size_t j = 0; j < out.size(); j++)
        out[j] += samples[j];
    }
  }
  unsigned active() const {
    unsigned n = 0;
    for (auto &v : rack.instruments[0].voices)
      n += bool(v.mode);
    return n;
  }
};

template <Wave W, unsigned N, int Gain> struct Native : Keys<W, N> {
  void render(std::span<int> out, std::span<const Event> events) {
    Keys<W, N>::render(out, events, Gain);
  }
};

enum Path {
  DuoVM,
  Next2,
  Compact2,
  Shared2,
  Raw8,
  Quiet8,
  Next8,
  Compact8,
  Shared8,
  Paths
};
inline constexpr const char *paths[] = {"duo",     "next2",   "compact2",
                                        "shared2", "raw8",    "quiet8",
                                        "next",    "compact", "shared"};
template <typename Fn> void run(int path, Fn fn) {
  switch (path) {
  case DuoVM:
    return fn(RackKeys(Duo));
  case Next2:
    return fn(Native<Next, 2, Original>{});
  case Compact2:
    return fn(Native<Compact, 2, Original>{});
  case Shared2:
    return fn(Native<Shared, 2, Original>{});
  case Raw8:
    return fn(RackKeys(Eight));
  case Quiet8:
    return fn(RackKeys(Quiet));
  case Next8:
    return fn(Keys<Next>{});
  case Compact8:
    return fn(Keys<Compact>{});
  case Shared8:
    return fn(Keys<Shared>{});
  default:
    std::abort();
  }
}
struct Result {
  int peak = 0, clipped = 0, first = -1, last = -1, voices = 0;
  uint32_t hash = 2166136261u;
};

template <typename Synth, typename Clock>
Result take(Synth &synth, const Score &score, int block, Sample *dest,
            Clock time) {
  Result result;
  unsigned cursor = 0;
  for (int f = 0; f < score.length; f += block) {
    Event batch[40];
    int mix[64];
    int count = std::min(block, score.length - f);
    auto events = score.window(f, count, cursor, batch);
    time(true);
    synth.render({mix, size_t(count)}, events);
    int clips = 0, peak = 0;
    for (int j = 0; j < count; j++) {
      dest[f + j] = dsp::saturate(mix[j]);
      clips += mix[j] != dest[f + j];
      peak = std::max(peak, std::abs(mix[j]));
    }
    time(false);
    result.voices = std::max(result.voices, int(synth.active()));
    result.clipped += clips;
    result.peak = std::max(result.peak, peak);
    for (int j = f; j < f + count; j++) {
      if (dest[j]) {
        if (result.first < 0)
          result.first = j;
        result.last = j;
      }
      result.hash = (result.hash ^ uint16_t(dest[j])) * 16777619u;
    }
  }
  if (synth.active() || cursor != score.n)
    std::abort();
  return result;
}
} // namespace ref
