#pragma once
#include "engine.hpp"

// Stand-ins for neighbouring labs. None of these voices, effects, demo clocks
// or recording buffers are linked by the routing library or required on Pico.
namespace studio {
using namespace patchbay;
constexpr unsigned rate = 48000;
enum Jack : Id {
  Keys,
  Pattern,
  Knob,
  Peer,
  Tape,
  Detect,
  MidiIn,
  MidiOut,
  A,
  B,
  Kit,
  Record,
  External,
  Send,
  VoiceA,
  VoiceB,
  Kick,
  Snare,
  RoomL,
  RoomR,
  Mic,
  Drone,
  AudioIn,
  AudioOut,
  Left,
  Right,
  USB1,
  USB2,
  Follower,
  USB3,
  USB4,
  ClickL,
  ClickR,
  Jacks
};
enum Fx : int {
  Transpose,
  Harmony,
  Velocity,
  Channel,
  Suppress,
  Gain,
  Room,
  Echo,
  Filter,
  Drive,
  Invert,
  FxCount
};
enum Action : int {
  Key,
  Play,
  Panic,
  Resume,
  Colour,
  Capture,
  Replay,
  Probe,
  Tempo,
  BlockSize,
  Tone,
  Wave,
  Remote,
  SetStep,
  Erase,
  Stereo,
  SnareDelay,
  PlaySteps,
  QuietLocal
};
struct Entry {
  uint32_t time;
  Id port;
  Event event;
};
struct Tap {
  float peak = 0;
  uint32_t events = 0;
};
struct Fixture {
  int type = -1;
  float ring[14400]{};
  unsigned head = 0;
  float low = 0;
  void clear();
};
struct Voice {
  float phase = 0, step = 0, level = 0, env = 0;
  int key = -1, channel = 0;
  bool held = false, down = false;
};
struct Instrument {
  Id input = A, output = VoiceA;
  Voice voices[16]{};
  unsigned next = 0;
  bool pedal[16]{};
  float tone = .55f;
  int timbre = 0;
  void midi(Event e);
  void render(Engine &engine);
  void quiet();
};
struct Panel {
  Engine engine;
  Instrument instrument[2];
  // Named fixtures for PC/WASM only. Retain the same effect when moved.
  Fixture bank[Jacks * maxInserts];
  int bankKind[Jacks * maxInserts]{};
  Wiring *wiring = nullptr;
  Event inject[maxEvents]{};
  Id destination[maxEvents]{};
  Entry history[512]{}, take[4096]{};
  Tap tap[Jacks]{};
  unsigned historyCount = 0, takeCount = 0, captureStart = 0, replayFrame = 0, replayIndex = 0;
  uint32_t rejectedNotes = 0, silenceRequests = 0;
  int pendingNotes = 0;
  bool capturing = false, replaying = false, playing = false, testing = false, stopping = false;
  int bpm = 104, step = -1, size = 48, sceneStep[16]{};
  unsigned frameInStep = 0, testPos = 0;
  int remainingSteps = -1;
  bool noteOn = false, stereo = true;
  float snareMemory[12000]{};
  unsigned snareIndex = 0;
  float snareSend = 0;
  int lastKey = 0;
  float detector = 0, dronePhase = 0, kitLevel[2]{}, kitPhase = 0;
  uint32_t noise = 1;
  float wavePhase = 0;
  // Buffered mono file input. A complete loop stays owned by the demo.
  float clip[rate * 8]{};
  unsigned clipFrames = 0, clipPosition = 0;
  unsigned sample = 0, rendered = 0;
  float stream[6][128]{};
  Panel();
  void edit();
  Error insert(Id port, int index, int kind, float p, bool bypass);
  Error apply();
  void session();
  Error command(int op, int a = 0, int b = 0, int c = 0);
  void tick();
  void render(unsigned frames);
  void resetSound();

private:
  void generators();
  void drums();

  void listen();
  void inspect();
};
const char *name(unsigned jack);
} // namespace studio
