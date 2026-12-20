#pragma once
#include "score.hpp"

// Offline listening fixtures for the programs named by Afterimage. No device,
// live transport, clock, file I/O, unseeded noise or platform oscillators.
namespace print25 {
struct Stereo {
  float l, r;
  Stereo operator*(float gain) const { return {l * gain, r * gain}; }
};
enum Stem { KeysA, KeysB, Room, Echo, Bass, Bell, stems };
struct Sample {
  Stereo parts[stems]{};
};

inline float wave(uint32_t phase) {
  const unsigned i = phase >> 21;
  const float u = (phase & 0x1fffffu) * (1.f / 2097152);
  return (sine[i] + (sine[i + 1] - sine[i]) * u) * (1.f / 32767);
}

// R05 sweep-1. Retarget from the last rendered value, even on a second
// write at the same frame. A Colour write never restarts pan or feedback.
struct Ramp {
  int from = 0, to = 0, elapsed = 240;
  int read() const { return elapsed == 240 ? to : Rack::scale(elapsed, 240, from, to); }
  void set(int x) {
    from = read();
    to = x;
    elapsed = 0;
  }
  int tick() {
    if (elapsed < 240) ++elapsed;
    return read();
  }
};

enum Program { Felt = 10, Glass = 11, Low = 12, Chime = 13 };
struct Voice {
  Midi note;
  Port port;
  unsigned track;
  Program program;
  bool down, sustained;
  uint32_t step, stringStep, partialStep, root = 0, string = 0, partial = 0;
  float level, rise = 0, hammer = 1, bloom = 1;

  void strike(Midi m, unsigned tr, Port p, int instrument) {
    note = m;
    track = tr;
    port = p;
    program = tr == 2 ? Low : tr == 5 ? Chime : Program(instrument);
    down = true;
    sustained = false;
    step = increments[m.a];
    stringStep = step + step / (program == Felt ? 720 : 430);
    partialStep = uint64_t(step) * (program == Felt ? 3011 : program == Chime ? 2713 : 4197) / 1000;
    level = m.b * (1.f / 127);
  }
  bool matches(const Gesture &g) const {
    return down && track == g.track && port == g.port && note.source == g.message.source &&
           (note.status & 15) == (g.message.status & 15) && note.a == g.message.a;
  }
  float tick(float colour) {
    root += step;
    string += stringStep;
    partial += partialStep;
    const bool ringing = down || sustained;
    rise += (1 - rise) * (program == Felt ? .006f : .012f);
    hammer *= .99964f;
    bloom *= .999961f;
    float x = wave(root);
    if (program == Low) {
      level *= ringing ? .999992f : .99962f;
      x += (.3f + .27f * bloom) * wave(root * 2) + .13f * wave(root * 3);
      return level * rise * .29f * x;
    }
    const float twin = wave(string), upper = wave(partial);
    if (program == Felt) {
      // Two gently beating strings. The short third partial follows the hammer.
      level *= ringing ? .999987f : .99987f;
      x = x * .72f + twin * .32f + (.08f + .32f * bloom) * wave(root * 2) +
          (.12f * bloom + .22f * hammer) * upper + .07f * hammer * wave(root * 5);
      return level * rise * .34f * x;
    }
    // Glass keeps the fundamental + variable octave of the R05 Glass example.
    // The upper mode and its detuned neighbour give the strike a longer halo.
    const bool bell = program == Chime;
    level *= ringing ? .999981f : (bell ? .999912f : .999939f);
    x = x * .76f + twin * .28f + (bell ? .19f : colour) * wave(root * 2) +
        (.40f * bloom + .26f * hammer) * upper + .14f * bloom * wave(partial + string);
    return level * rise * (bell ? .23f : .327f) * x;
  }
};

// Four unequal delay lines with a loss on every reflection.
struct Chamber {
  float line[4][3061]{};
  int pos[4]{};
  Stereo tick(float input) {
    constexpr int sizes[] = {1559, 1877, 2333, 3061};
    float a[4];
    for (int i = 0; i < 4; ++i)
      a[i] = line[i][pos[i]];
    const float half = .5f * (a[0] + a[1] + a[2] + a[3]);
    for (int i = 0; i < 4; ++i) {
      line[i][pos[i]] = input + .70f * (half - a[i]);
      if (++pos[i] == sizes[i]) pos[i] = 0;
    }
    return {(a[0] + a[2] - a[3]) * .125f, (a[1] + a[3] - a[0]) * .125f};
  }
};

struct Delay {
  // Half a second covers both tempos. Refuse longer taps before rendering.
  static constexpr unsigned size = hz / 2;
  Stereo ring[size]{}, tone{};
  unsigned pos = 0;
  Stereo tick(Stereo in, unsigned period, float feedback) {
    const auto old = ring[(pos + size - period) % size];
    tone.l += .42f * (old.r - tone.l);
    tone.r += .42f * (old.l - tone.r);
    ring[pos] = {in.l + feedback * tone.l, in.r + feedback * tone.r};
    if (++pos == size) pos = 0;
    return tone * .48f;
  }
};

struct Sound {
  Rack state;
  Voice voices[16]{};
  unsigned count = 0;
  Ramp pan, colour, feedback;
  Chamber room;
  Delay echo;
  unsigned period = 0;
  float roomSend = 0;
  unsigned change = 0;

  bool tempo() {
    period = (hz * 45000u) / state.bpm; // dotted eighth
    return period <= Delay::size;
  }
  bool attack(Midi m, unsigned track, Port port) {
    if (count == 16) return false;
    auto &v = voices[count++];
    v = {};
    v.strike(m, track, port, state.instrument);
    return true;
  }
  bool accept(const Gesture &g) {
    state.accept(g);
    if (!state.complete()) return false;
    auto m = g.message;
    if (m.on()) return attack(m, g.track, g.port);
    if (m.off()) {
      for (unsigned i = 0; i < count; ++i) {
        auto &v = voices[i];
        if (!v.matches(g)) continue;
        v.down = false;
        v.sustained = v.track == 0 && state.pedal >= 64;
        return true;
      }
      return false; // a mismatch would be an error in this pinned fixture
    }
    if (g.direct && g.kind == CueKind::Tempo) return tempo();
    if (g.direct && g.kind == CueKind::Effect && state.effect == 21) change = 240;
    const bool parameter = g.direct && g.kind == CueKind::Parameter;
    const int cc = (m.status & 240) == 176 && !g.track ? m.a : -1;
    if (cc == 64 && state.pedal < 64)
      for (unsigned i = 0; i < count; ++i)
        voices[i].sustained = false;
    if ((parameter && g.target == 1) || cc == 1) {
      pan.set(state.pan);
      feedback.set(state.feedback);
    }
    if (parameter || cc == 1 || cc == 74) colour.set(state.colour);
    return true;
  }
  Sample tick() {
    Sample sample;
    const float bright = colour.tick() * .0001f;
    const float repeats = feedback.tick() * .0001f;
    // Equal power. One quarter cycle (2^30 phase units) over 20000 steps.
    const uint32_t angle = uint32_t((pan.tick() + 10000) * 53687);
    float keys = 0, bass = 0, bell = 0;
    unsigned keep = 0;
    for (unsigned i = 0; i < count; ++i) {
      auto &v = voices[i];
      float x = v.tick(bright);
      if (v.track == 0)
        keys += x;
      else if (v.track == 2)
        bass += x;
      else
        bell += x;
      if (v.down || v.sustained || v.level > .000012f) {
        if (keep != i) voices[keep] = v;
        ++keep;
      }
    }
    count = keep;
    const Stereo dry{keys * wave(0x40000000u - angle), keys * wave(angle)};
    sample.parts[state.group ? KeysB : KeysA] = dry;
    sample.parts[Bass] = {bass, bass};
    sample.parts[Bell] = {bell * .7f, bell * .87f};
    // A program change switches the send. The old room can still decay.
    // Taper the last input to avoid a step in each delayed reflection.
    if (state.effect == 20) roomSend = keys;
    const float tail = change ? --change / 240.f : 0;
    sample.parts[Room] = room.tick(state.effect == 20 ? keys : roomSend * tail);
    sample.parts[Echo] = echo.tick(state.effect == 21 ? dry * (1 - tail) : Stereo{}, period, repeats);
    return sample;
  }
};
} // namespace print25
