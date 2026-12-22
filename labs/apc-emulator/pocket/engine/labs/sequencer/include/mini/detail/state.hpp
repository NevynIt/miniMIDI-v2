#pragma once
// Private storage for static allocation. Applications use the types in sequencer.hpp.
namespace mini::detail {
using Time = int64_t; // 1/1000 tick. A frame advances by exactly milliBpm units.
constexpr Time unit = 1000, quarter = beat * unit, measure = bar * unit;
struct Item {
  Id id;
  uint32_t at, gate;
  Midi midi;
  uint32_t firstLap;
  uint16_t passIndex;
  uint8_t track, slot, chance, repeats, every;
};
struct Tail {
  Time due;
  Midi midi;
  Id id;
  uint8_t track;
  Port port;
};
struct Playing {
  Voice voice;
  bool carryRelease; // a literal note still following its original phrase
};
struct History {
  Time position;
  Midi midi;
};
struct Next {
  Time time;
  int row;
  int repeat;
};
struct Track {
  Mix mix;
  int slot = 0, chain[maxChain]{}, count = 0, index = 0;
  bool enabled = true;
  Time pos = 0, prev = -1;
  uint32_t remainder = 0; // fractional musical unit on free and half-speed tracks
  uint32_t lap = 0;
  Next next{};
  bool dirty = true, ordered = false;
};
struct State {
  Frame now = 0;
  Time clock = 0, position = 0;
  const CueTrack *cues = nullptr;
  Time cueFrom = 0; // first unserved musical unit (1/1000 tick)
  Tick nextCue = -1;
  uint32_t seed = 1, run = 0;
  Id serial = 0;
  bool running = false, paused = false;
  int rate = 120000, target = 120000;
  Clock sync = Clock::Internal;
  Frame lastPulse = 0, smoothing = 0;
  Frame pulses[6]{};
  unsigned nPulses = 0;
  Track track[tracks];
  Pattern patterns[tracks][slots];
  Scene scenes[slots];
  Item items[maxRows];
  // One-based links preserve insertion order and make playback cost local to a slot.
  uint16_t first[tracks][slots]{}, last[tracks][slots]{}, next[maxRows]{};
  int used = 0;
  Pass passes[maxPasses];
  int passCount = 0;
  Tail queue[queueSize];
  int queueCount = 0;
  Playing voices[maxVoices];
  int voiceCount = 0;
  Pending pending[maxRequests];
  int pendingCount = 0;
  History history[historySize];
  int historyStart = 0, historyCount = 0;
  Time droppedBefore = -1, skipped = 0; // Capture uses position minus jumps
  int rec = -1, recordSlot = 0;
  bool freeTake = false;
  Frame start = 0;
  Id group = 0, pass = 0;
  uint32_t recLap = 0;
  Arp arp;
  Midi keys[16]{};
  int keyCount = 0, arpTrack = 0;
  bool down[128]{};
  int pressed = 0;
  uint32_t arpStep = 0;
  Time arpDue = 0;
  Stats stats;
};
} // namespace mini::detail
