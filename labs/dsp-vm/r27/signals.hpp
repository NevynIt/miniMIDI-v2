#pragma once
#include "dsp/program.hpp"
#include "score.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace undertow {
using dsp::Sample;
using dsp::saturate;
using dsp::scale;
using dsp::sine;
using dsp::Word;
static_assert(sizeof(Sample) == 2 && sizeof(dsp::Phase) == 4 && dsp::one == 32768);
constexpr unsigned Rate = 48000, Bar = 115200, EndMusic = 4 * Bar, End = 5 * Bar;
constexpr unsigned MaxPull = 64;

// The performance owns the hit pattern. The detector below sees only the PCM it produced.
struct Sources {
  struct Output {
    Sample drum, bass, bell;
  };
  uint32_t kickPhase{}, bassPhase{}, noise = 19;
  unsigned hit = 0, bassNote = 0, bassStep = 0;
  int impact = 0, body = 0, bassLevel = 0, grace = 0;
  static constexpr unsigned drums[] = {17, 21619, 36011, 57631, 72029, 93623, 108007};
  static constexpr int velocity[] = {31000, 18500, 24600, 30500, 15000, 25200, 19500};
  static constexpr unsigned bassAt[] = {1021, 29521, 50273, 79817};
  static constexpr unsigned roots[] = {36, 32, 39, 34};
  static constexpr int bassVol[] = {29000, 17400, 25200, 21300};
  Output next(unsigned frame) {
    unsigned beat = frame % Bar;
    if (frame < EndMusic && beat == drums[hit]) {
      kickPhase = 0;
      impact = body = velocity[hit];
      hit = (hit + 1) % std::size(drums);
    }
    if (frame < EndMusic && beat == bassAt[bassNote]) {
      bassStep = step[roots[frame / Bar] + (bassNote == 2 ? 7 : 0)];
      bassPhase = 0;
      grace = 160;
      bassLevel = bassVol[bassNote];
      bassNote = (bassNote + 1) % std::size(bassAt);
    }
    // A pitched drum with a noise transient. The bell is its 1 kHz partial,
    // free-running even when the drum amplitude falls to zero.
    const Sample bell = sine(uint32_t((uint64_t(frame % 48) << 32) / 48));
    noise ^= noise << 13;
    noise ^= noise >> 17;
    noise ^= noise << 5;
    int tick = (int16_t(noise) + int(bell)) / 2;
    auto drum = saturate(scale(sine(kickPhase), body) * 3 / 4 + scale(tick, impact) / 4);
    kickPhase += 4921317u + unsigned(impact) * 850;
    impact -= (impact + 191) / 192;
    body -= (body + 1359) / 1360;
    int low = int(sine(bassPhase)) * 3 + sine(2 * bassPhase);
    auto bass = scale(low / 4, bassLevel * (160 - grace) / 160);
    bassPhase += bassStep;
    if (grace)
      --grace;
    else
      bassLevel -= (bassLevel + 5199) / 5200;
    return {drum, bass, bell};
  }
};

// Peak follower with separate arm and release levels. Decays through zero without
// a fixed-point floor. Keep listening while the player changes the trigger source.
struct Follower {
  int level = 0;
  bool armed = true;
  bool tick(Sample pcm) {
    const int magnitude = pcm < 0 ? -int(pcm) : int(pcm);
    level = std::min(32767, std::max(magnitude, level - (level + 1199) / 1200));
    if (level < 2600)
      armed = true;
    if (!armed || level < 7500)
      return false;
    armed = false;
    return true;
  }
};

// Simulated sequencer peer. No free-running note clock and no access to the score.
// Return ordered note boundaries. A release always names the original sounding key.
struct Arp {
  int current = 0, index = 0;
  unsigned ends = 0;
  struct Events {
    int16_t off{}, on{};
  };
  Events tick(unsigned frame, unsigned root, bool edge) {
    constexpr int intervals[] = {0, 7, 10, 14, 12, 7, 3, 10};
    Events e;
    if (current && (!root || frame >= ends || edge)) {
      e.off = current;
      current = 0;
    }
    if (root && edge) {
      current = root + intervals[index];
      index = (index + 1) % std::size(intervals);
      ends = frame + 4944;
      e.on = current;
    }
    return e;
  }
};

struct Glass {
  Word op[6]{};
  int env = 0;
  Sample (*const fm)(Sample, Word *) = dsp::native(7)->group;
  Sample tick(Arp::Events e, bool down, int colour) {
    if (e.on) {
      op[1] = step[e.on];
      op[4] = 3 * op[1];
    }
    env = down ? std::min(15600, env + 123) : env - (env + 2463) / 2464;
    op[2] = env;
    op[5] = colour * 32768 / 10000;
    return fm(0, op);
  }
};

// Four mutually coupled delay lines, orthogonal Hadamard mixing, damped feedback.
// Delay lengths are in frames. Cutting the input leaves the tank ringing.
struct Room {
  static constexpr int size[] = {1543, 1877, 2137, 2557};
  Sample lines[1543 + 1877 + 2137 + 2557]{};
  int cursor[4]{}, low[4]{};
  struct Stereo {
    Sample left, right;
  };
  Stereo tick(Sample in) {
    int pos[4], start = 0;
    for (int i = 0; i < 4; ++i) {
      pos[i] = start + cursor[i];
      start += size[i];
      if (++cursor[i] == size[i])
        cursor[i] = 0;
      low[i] = (2 * lines[pos[i]] + low[i]) / 3;
    }
    int a = low[0] + low[1], b = low[0] - low[1], c = low[2] + low[3], d = low[2] - low[3];
    int mix[] = {a + c, b + d, a - c, b - d};
    for (int i = 0; i < 4; ++i)
      lines[pos[i]] = saturate((i == 3 ? -in : in) / 2 + mix[i] * 13 / 32);
    return {saturate((b + c) / 2), saturate((a - d) / 2)};
  }
};
struct Echo {
  Sample delay[9600]{};
  unsigned at = 0;
  Sample tick(Sample in, int feedback) {
    Sample old = delay[at];
    delay[at] = saturate(in + scale(old, feedback * 32768 / 10000));
    if (++at == std::size(delay))
      at = 0;
    return old;
  }
};

enum Source : unsigned { None, Drum, Bass, Bell };
struct Route {
  unsigned source, depth, width; // source ID, CC units, update period in frames
  bool valid() const {
    return source <= Bell && depth <= 127 &&
           (width == 1 || width == 32 || width == 48 || width == 64);
  }
};
struct Patch {
  Route filter{Drum, 120, 1}, send{Bass, 117, 1}, tremolo{Bell, 52, 1};
  unsigned root = 60, trigger = Drum;
  bool valid() const {
    return filter.valid() && send.valid() && tremolo.valid() &&
           (!root || (root >= 36 && root <= 84)) && trigger <= Bass;
  }
};
struct Inputs {
  Sample values[4]{};
};
struct Taps {
  Inputs at32{}, at48{}, at64{}, now{};
  void publish(unsigned frame, Inputs v) {
    now = v;
    if (frame % 32 == 0)
      at32 = v;
    if (frame % 48 == 0)
      at48 = v;
    if (frame % 64 == 0)
      at64 = v;
  }
  Sample read(Route r) const {
    const Inputs &from = r.width == 1 ? now : r.width == 32 ? at32 : r.width == 48 ? at48 : at64;
    return from.values[r.source];
  }
};
inline int unipolar(Route r, int v) { return r.source == Bell ? (v + 32768) / 2 : v; }
inline int amount(Route r, int v) {
  if (r.source == None)
    return 0;
  return unipolar(r, v) * int(r.depth) / 127;
}
inline Sample amplitude(Route r, int v) {
  if (r.source == None)
    return 32767;
  return 32767 - (32767 - unipolar(r, v)) * int(r.depth) / 127;
}
} // namespace undertow
