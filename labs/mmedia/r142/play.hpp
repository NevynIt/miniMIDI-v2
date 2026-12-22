#pragma once
#include "audio.hpp"
#include "score.hpp"

// Digital test bench. One in-flight request, a ms clock, unchanged R134
// compact cache. Timing samples are microseconds per logical request.
namespace r142 {
using namespace r134;
constexpr unsigned Duration = 4000, Frames = Duration * 48, MaxTrace = 512;
struct Metrics {
  uint32_t setup, preload, resident, reads, bytes, late, starved, missing,
      attacks, peak, clipped, steals, dropped, first, last, refillUs, lateBytes,
      releases, ended;
};
static_assert(sizeof(Metrics) == 19 * 4);

struct Trial {
  Slot slot;
  Reader reader;
  IO disk;
  unsigned timings[MaxTrace], traceLength, setupBytes;
  Metrics result;
  int16_t pcm[2][Frames];
  uint8_t marks[Duration], page[Chunk];
  IO io() {
    return {this,
            [](void *t, const char *path, Stamp &out) {
              auto &d = static_cast<Trial *>(t)->disk;
              return d.stat(d.ctx, path, out);
            },
            [](void *t, const char *path, uint32_t offset, uint8_t *dst,
               unsigned n) {
              auto &a = *static_cast<Trial *>(t);
              if (!a.disk.read(a.disk.ctx, path, offset, dst, n))
                return false;
              a.result.setup += a.timings[0];
              a.setupBytes += n;
              return true;
            },
            nullptr};
  }
  static void score(Stage &s, unsigned ms, unsigned key, unsigned velocity,
                    unsigned mode, unsigned count) {
    if (mode >= 6)
      return tick(s, ms, Pattern(mode - 6), count);
    auto event = [&](unsigned at, unsigned off, unsigned note, unsigned vel) {
      if (note > 127)
        return;
      if (ms == at)
        s.note(note, vel);
      if (ms == off)
        s.off(note);
    };
    switch (mode) {
    case 1:
      event(0, 1400, key, velocity);
      event(1600, 2450, key + 12, velocity);
      event(2650, 3650, key + 24, velocity);
      break;
    case 2:
      for (unsigned i = 0; i < 3; i++)
        event(0, 3600, key + i * 12, velocity);
      break;
    case 3: {
      event(0, 190, key, velocity);
      if (ms == 110)
        s.sustain(true);
      if (ms == 1200)
        s.sustain(false);
      // Pitch wheel proxy. R12 exposes a step but has no MIDI bend API.
      // Keep the active region, also while the pedal holds a released key.
      if (ms == 120 || ms == 280 || ms == 430)
        for (auto &v : s.current->player.voices)
          if (v.z) {
            int bend = ms == 120 ? 2 : ms == 280 ? -2 : 0;
            float pitch =
                float((int(v.key) - v.z->root + bend) * 100 + v.z->cents) /
                1200;
            v.step = unsigned(std::clamp(float(v.z->rate) * (65536.0f / 48000) *
                                             std::exp2(pitch),
                                         1.0f, 4194304.0f));
          }
      break;
    }
    case 4: {
      constexpr unsigned steps[] = {0, 4, 7, 12, 16, 19, 22, 24};
      for (unsigned i = 0; i < count; i++)
        event(0, 3600, key + steps[i], velocity);
      break;
    }
    case 5:
      for (unsigned i = 0; i < 8; i++)
        event(i * 350, i * 350 + 150, key, i % 2 ? 80 : 79);
      break;
    default:
      event(0, 3600, key, velocity);
    }
  }
  Error run(const char *path, unsigned ordinal, unsigned key, unsigned velocity,
            unsigned mode, unsigned count, unsigned stall,
            unsigned rolling = Rolling) {
    if (!traceLength || traceLength > MaxTrace || key > 127 || !velocity ||
        velocity > 127 || mode > 9 || !count || count > 8 || rolling < 2 ||
        rolling >= R12_PAGES)
      return Error::limit;
    result = {};
    setupBytes = 0;
    auto e = slot.prepare(reader, io(), path, ordinal, 1, rolling);
    if (e != Error::ok)
      return e;
    auto &m = result;
    m.preload = setupBytes - reader.transferred;
    for (unsigned i = 0; i < slot.s.zones; i++)
      m.resident += slot.resident(i);
    Stage s{};
    s.activate(slot, 1);
    auto &player = slot.player;
    auto &stats = player.stats;
    unsigned due = 0, cost = 0;
    bool busy = false;
    for (unsigned ms = 0; ms < Duration; ms++) {
      score(s, ms, key, velocity, mode, count);
      auto before = stats.missing, reads = m.reads;
      for (unsigned guard = 0; guard < R12_PAGES; guard++) {
        if (!busy && player.request()) {
          busy = true;
          cost = m.reads + 1 == stall ? 130000 : timings[m.reads % traceLength];
          due = ms * 1000 + cost;
        }
        if (!busy || ms * 1000 < due)
          break;
        auto q = player.cache.request;
        if (!slot.s.read(disk, q, page) || !slot.supply(1, q, page))
          return Error::io;
        m.refillUs += cost;
        ++m.reads;
        m.bytes += q.size;
        if (ms >= 1000) {
          ++m.late;
          m.lateBytes += q.size;
        }
        busy = false;
      }
      s.render48(pcm[0] + ms * 48, pcm[1] + ms * 48);
      marks[ms] =
          (reads != m.reads ? 1 : 0) | (before != stats.missing ? 2 : 0);
    }
    m.starved = stats.starved;
    m.missing = stats.missing;
    m.attacks = stats.attacks;
    m.releases = stats.releases;
    m.peak = stats.peakVoices;
    m.clipped = stats.clipped;
    m.steals = stats.steals;
    m.dropped = stats.dropped;
    m.ended = !player.active();
    m.first = Frames;
    for (unsigned i = 0; i < Frames; i++)
      if (pcm[0][i] || pcm[1][i]) {
        m.first = std::min(m.first, i);
        m.last = i;
      }
    return Error::ok;
  }
};
} // namespace r142
