#pragma once
#include <cstddef>
#include <cstdint>

// Version 1. Single writer, no platform dependencies, no allocation on the audio path.
namespace mini {
using Frame = uint64_t; // Absolute 48 kHz reference frame, independent of the output device.
using Tick = int64_t;
using Id = uint32_t;
constexpr int apiVersion = 1, hz = 48000, tracks = 8, slots = 8, maxRows = 1536, maxPasses = 128,
              historySize = 768, queueSize = 256, maxVoices = 128, maxRequests = 48, maxChain = 8;
constexpr Tick beat = 2880000, step = beat / 4, bar = beat * 4, maxLength = beat * 256;
constexpr int keep = -1, halt = -2, none = -3;
struct Target {
  int track = 0, slot = 0;
};
struct Midi {
  uint8_t status = 0, a = 0, b = 0, source = 0;
  bool on() const { return (status & 240) == 144 && b; }
  bool off() const { return (status & 240) == 128 || ((status & 240) == 144 && !b); }
  static Midi note(int key, int velocity = 100, int channel = 0, int source = 0);
  static Midi cc(int number, int value, int channel = 0, int source = 0);
};
enum class Port : uint8_t { Playback, Arp, Echo, Control, Direct, Cue };
struct Output {
  Frame frame;
  Tick position;
  Midi midi;
  Port port;
  uint8_t track;
  Id id;
};
enum class Status : uint8_t {
  Applied,
  Queued,
  Cancelled,
  Invalid,
  Full,
  Empty,
  Busy,
  TooShort,
  HistoryLost
};
struct Result {
  Status status = Status::Applied;
  Id id = 0;
  explicit operator bool() const { return status == Status::Applied || status == Status::Queued; }
};
struct Notice {
  Frame frame;
  Result result;
};
class CueTrack;
enum class CueKind : uint8_t { Tempo, Instrument, Effect, Routes, Parameter };
struct CueOutput {
  Frame frame; // same 48 kHz clock as Output
  Tick at;     // authored tick, including completed cue-track laps
  Id id;
  CueKind kind;
  int target, value;
};
// First frame reaching a completed bar of played time. A seek consumes no time.
struct PlayedBar {
  Frame frame;
  Tick position; // score position, which may have jumped
  uint64_t index; // number of complete bars played
  int milliBpm;
};
struct Sink {
  void *context = nullptr;
  void (*send)(void *, const Output &) = nullptr;
  void (*notify)(void *, Notice) = nullptr;
  void (*cue)(void *, const CueOutput &) = nullptr;
  // Optional clock observation, before any deliveries on the marked frame.
  void (*boundary)(void *, const PlayedBar &) = nullptr;
  // Optional 24 PPQN edge, while playing only. The caller chooses destinations.
  void (*pulse)(void *, Frame) = nullptr;
};
// gate == 0 preserves one literal message. A positive gate creates a paired note.
struct Event {
  Tick at = 0, gate = 0;
  Midi midi{};
  int chance = 100, repeats = 1, every = 1;
};
struct Row {
  Id id;
  Target target;
  Event event;
  Id pass;
};
struct Pass {
  Id id, group;
  Target target;
  bool muted;
};
enum class Direction : uint8_t { Forward, Reverse, Pendulum };
struct Mix {
  int transpose = 0, velocity = 100, swing = 0, speed = 0; // speed is -1, 0, 1 for half, normal, double
  Direction direction = Direction::Forward;
  bool mute = false, solo = false;
  int echoes = 0;
  Tick delay = beat / 2;
};
struct Curve {
  int cc = 74, channel = 0;
  bool enabled = false, linear = true;
  uint8_t values[16]{};
};
struct Pattern {
  Tick length = bar;
  bool loop = true;
  Frame freeFrames = 0; // zero follows transport
  Curve curve{};
};
struct Scene {
  int slots[tracks];
}; // keep, halt or a slot number
enum class Op : uint8_t {
  Launch,
  Scene,
  StopTrack,
  Stop,
  Play,
  Overdub,
  EndTake,
  Sync,
  Send,
  Cue,
  One
};
enum class When : uint8_t { Now, NextBar, AtFrame, AtPosition };
struct Request {
  Op op;
  Target target{};
  When when = When::Now;
  Frame frame = 0;
  Midi data{};
  Id id = 0;
  Tick position = 0; // AtPosition follows tempo changes. AtFrame stays absolute.
};
struct Pending {
  Request request;
  Tick at;
};
enum class Input : uint8_t { Record, Arp, Echo, Monitor, Clock };
struct InputEvent {
  Frame frame;
  Input input;
  Midi midi;
  int track = 0;
};
enum class Order : uint8_t { Up, Down, Bounce, Played, Random };
struct Arp {
  Tick interval = step;
  int gate = 68, octaves = 1;
  Order order = Order::Up;
  bool latch = false;
};
struct Playhead {
  int slot;
  bool enabled;
  Tick position;
  uint32_t lap;
  int pending;
  int chain[maxChain];
  int count, index;
};
enum class Clock : uint8_t { Internal, Following, Freewheel };
struct Transport {
  Frame frame;
  Tick position;
  int milliBpm;
  bool playing, paused;
  Clock clock;
  int recorder;
  bool freeTake;
  uint32_t seed;
  uint32_t run;
};
struct Stats {
  uint32_t emitted = 0, rejected = 0, overflow = 0, late = 0, cancelled = 0, historyWraps = 0,
           peakQueue = 0, peakVoices = 0, peakRows = 0, peakBurst = 0;
  Frame maxLate = 0;
  uint32_t cues = 0;
};
struct Scheduled {
  Tick remaining;
  Midi midi;
  int track;
  Port port;
  Id id;
};
struct Voice {
  Midi midi;
  int track;
  Port port;
  Id id;
};
struct Preview {
  Tick distance;
  Midi midi;
  Id id;
};
} // namespace mini
#include "detail/state.hpp"
namespace mini {
class Sequencer {
public:
  explicit Sequencer(Sink sink = {});
  Sequencer(const Sequencer &) = delete;
  Sequencer &operator=(const Sequencer &) = delete;
  void reset(uint32_t seed = 1);
  void attach(Sink sink) { out_ = sink; }
  // Optional score-wide control track. The caller owns its storage and edits
  // it between service calls. reset() detaches it. See mini/cues.hpp.
  void bind(const CueTrack *track) { d.cues = track; }
  const CueTrack *cues() const { return d.cues; }
  Transport transport() const;
  Playhead head(int track) const;
  const Stats &stats() const { return d.stats; }
  Result tempo(int milliBpm);
  void play();
  void pause();
  void advanceStep();
  void stop();
  // Jump the score. The next playing window includes the landing tick. No chase.
  // Absolute frame requests, sounding notes and committed releases/echoes survive.
  Result seek(Tick position);
  void markOne();
  void panic();
  // Frame intervals are half-open. Inputs at the same frame retain caller order.
  // process() takes a sorted span. advance() is also the injectable virtual clock.
  Result process(Frame end, const InputEvent *input = nullptr, size_t count = 0);
  void advance(Frame frames);
  Result input(Input port, Midi midi, int track = 0);
  Result request(Request request);
  Result cancel(Id id);
  Result scene(int number, const Scene &);
  Scene scene(int number) const;
  Result chain(int track, const int *slots, int count);
  Result mix(int track, const Mix &);
  Mix mix(int track) const;
  Result arp(const Arp &);
  Arp arp() const { return d.arp; }
  Result pattern(Target, const Pattern &);
  Pattern pattern(Target) const;
  Result copy(Target from, Target to);
  Result clear(Target);
  Result add(Target, const Event &);
  Result update(Id row, const Event &);
  Result erase(Id row);
  Result capture(Target, bool launch = true);
  Result beginFree(Target);
  Result closeFree();
  Result beats(Target, int count, bool setTempo = false);
  Result overdub(int track);
  void endTake();
  Result mutePass(Id pass, bool mute);
  Result undo(Target);
  // Inspection is independent of the event sink. IDs remain stable across edits.
  int rows() const { return d.used; }
  bool row(int index, Row &out) const;
  int passes() const { return d.passCount; }
  bool pass(int index, Pass &out) const;
  int voices() const { return d.voiceCount; }
  bool voice(int index, Voice &out) const;
  int scheduled() const { return d.queueCount; }
  bool scheduled(int index, Scheduled &out) const;
  int pending() const { return d.pendingCount; }
  bool pending(int index, Pending &out) const;
  bool preview(int track, Preview &out) const;

private:
  detail::State d;
  Sink out_;
  Id id();
  Result report(Status, Id);
  Result execute(const Request &);
  void cancelSlot(int);
  void launch(int track, int slot, bool inChain = false);
  void stopTrack(int track);
  void stopTransport(bool rewind);
  void releaseRaw(int track, Id pass = 0, Id group = 0);
  void send(int track, Midi midi, Port port, Id id, bool literal = false);
  void hit(int track, Midi midi, Port port, Tick duration, Id id, bool echo);
  void push(detail::Tail);
  void applyDue();
  void cycle();
  void service(Frame end, detail::Time stopAt);
  Frame nextWake(Frame limit);
  void advanceClocks(Frame frames);
  void pulse();
  void held(Midi midi, int track);
  void runArp();
  Result record(Midi midi);
  Result insert(Target, const Event &, Id pass = 0, uint32_t firstLap = 0);
  void eraseIndex(int index);
  void prune(Target);
  Id startPass(Target, Id group);
  void findNext(int track, detail::Next &next) const;
  void renderTrack(int track);
};
} // namespace mini
