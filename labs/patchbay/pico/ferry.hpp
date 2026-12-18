#pragma once
#include "patchbay/engine.hpp"
#include <cstdint>

#ifndef PATCHBAY_FIXED16
#error Night Ferry requires the Fixed16 Patchbay build
#endif

namespace ferry {
using patchbay::Engine;
using patchbay::Event;
using patchbay::Id;
constexpr unsigned samples = 64, rate = 48000, stepFrames = 6000, section = stepFrames * 32;
enum Jack : Id {
  KeysA,
  KeysB,
  Call,
  Reply,
  Bass,
  Drums,
  BellIn,
  StringIn,
  SubIn,
  KitIn,
  MidiA,
  MidiB,
  InputL,
  InputR,
  Bell,
  String,
  Sub,
  Kit,
  Wet,
  Left,
  Right,
  Send
};
enum Op : uint8_t { Wire, Audio, Scene, Tour, Play, Panic, Resume, Mix, Fifth, Swap };
struct Edit {
  Op op;
  uint8_t row = 0, value = 0;
};
struct Map {
  uint8_t midi[6], audio[7], mix, fifth;
};
struct Status {
  Map map;
  unsigned scene, tour, playing, muted, position, delayed, errors, dropped, revision, levelL,
      levelR;
};
struct Frame {
  int16_t l, r;
};
using Output = void (*)(int port, Event event);
struct Voice {
  uint32_t phase = 0, step = 0;
  int level = 0, target = 0;
  uint8_t key = 0, channel = 0;
};
struct Part {
  Id in = 0, out = 0;
  Voice voices[3]{};
  unsigned next = 0;
  int hit[3]{};
  uint32_t random = 1, beat = 0;
  static void render(void *, Engine &);
  void note(Event);
  int16_t sample();
};
class Rig {
public:
  bool init();
  void reset();
  bool edit(Edit);
  // Operate on one core. Commands precede a complete 64-frame render.
  bool render(const Frame *input, Frame *output, const Event *events, unsigned count,
              Output midi = nullptr);
  Status status() const;
  Engine engine;

private:
  static void echo(void *, Engine &);
  static void harmony(void *, patchbay::Block &, unsigned, patchbay::Parameter);
  void pattern();
  void cue(unsigned step, uint8_t offset, bool release);
  void silence();
  bool route(const Map &);
  Part parts[4]{};
  Map map{};
  int16_t delay[18000]{}; // dotted eighth at 120 BPM
  unsigned head = 0, valid = 0;
  int low = 0;
  bool playing = true, tour = true, sendRelease = false;
  unsigned scene = 0, position = 0, errors = 0;
  unsigned peakL = 0, peakR = 0;
};
bool parse(const char *, Edit &);
} // namespace ferry
