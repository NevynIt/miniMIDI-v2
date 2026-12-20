#pragma once
#include "retrospective.hpp"

// One performance owner, called between half-open service windows. No console,
// USB, screen, clock device or storage policy. The patchbay assigns port IDs.
namespace mini {

enum class RecordStart : uint8_t { Play, FirstNote };
using Ports = uint16_t;
constexpr Ports portBit(int id) {
  return unsigned(id) < 16 ? Ports(1u << id) : 0;
}

struct Settings {
  RecordStart start = RecordStart::Play;
  int follow = -1, remote = -1; // -1 = internal clock / local transport only
  Ports transmit = 0;
  Ports monitor = 0, record = 0;
  static Settings fresh(Ports musical) {
    Settings s;
    s.monitor = s.record = musical;
    return s;
  }
};

struct Applied {
  Settings settings;
  Transport transport;
  Target armed;
  bool panic;
  uint32_t revision;
};

struct Opening {
  Settings settings;
  int milliBpm = 0;
  HeldKeys<24> held;
  Ports pedal[16]{}; // bit per channel, indexed by source
  int program[16]{}; // last delivered PC + 1 by channel, zero if absent
  void observe(const Gesture &e) {
    held.observe(e);
    const auto &m = e.message;
    const unsigned channel = m.status & 15;
    if ((m.status & 240) == 192) program[channel] = m.a + 1;
    if ((m.status & 240) != 176 || m.a != 64 || m.source >= 16) return;
    if (m.b >= 64)
      pedal[m.source] |= portBit(channel);
    else
      pedal[m.source] &= ~portBit(channel);
  }
};

// Optional retrospective tap. The default observes only the recorder input.
// A separate, explicit score tap can print the band alongside that input.
// It never connects playback back to overdub.
template <size_t Rows = 512> class Performance {
  Sequencer &song;
  Sink output;
  Ports musical;
  Settings settings_;
  Target armed_{none, none};
  bool panic_ = false, started = false, printScore;
  uint32_t revision = 0;
  Retrospective<Opening, Rows> history;
  Opening live{};

  void tap(const Gesture &e) {
    if (started && song.transport().playing) history.push(e);
    live.observe(e);
  }
  static void midiOut(void *p, const Output &o) {
    auto &s = *static_cast<Performance *>(p);
    if (s.printScore && o.port != Port::Direct) s.tap(Gesture::midi(o));
    if (s.output.send) s.output.send(s.output.context, o);
  }
  static void cueOut(void *p, const CueOutput &o) {
    auto &s = *static_cast<Performance *>(p);
    if (s.printScore && s.started) s.history.push(Gesture::cue(o, 0));
    if (s.output.cue) s.output.cue(s.output.context, o);
  }
  static void changed(void *p, Notice n) {
    auto &s = *static_cast<Performance *>(p);
    if (s.output.notify) s.output.notify(s.output.context, n);
  }
  static void boundary(void *p, const PlayedBar &b) {
    auto &s = *static_cast<Performance *>(p);
    s.live.milliBpm = b.milliBpm;
    s.history.boundary(b, s.live, s.live.held.complete);
    if (s.output.boundary) s.output.boundary(s.output.context, b);
  }
  static void pulse(void *p, Frame at) {
    auto &s = *static_cast<Performance *>(p);
    if (s.output.pulse) s.output.pulse(s.output.context, at);
  }
  void attach() {
    song.attach({this, midiOut, changed, cueOut, boundary, settings_.transmit ? pulse : nullptr});
  }
  void disarm() { armed_ = {none, none}; }
  // Re-enable exhausted one-shot slots on a deliberate rewind. A track
  // stopped early, a remote Continue or a jump must not launch them.
  void rewind(bool emergency = false) {
    bool exhausted[tracks]{};
    for (int i = 0; i < tracks; ++i) {
      auto h = song.head(i);
      auto p = song.pattern({i, h.slot});
      exhausted[i] = !h.enabled && !p.loop && h.position >= p.length;
    }
    started = false;
    if (emergency)
      song.panic();
    else
      song.stop();
    for (int i = 0; i < tracks; ++i)
      if (exhausted[i]) song.request({Op::Launch, {i, song.head(i).slot}});
  }
  Result start(bool restart) {
    if (panic_) return {Status::Busy};
    if (restart) rewind();
    if (song.transport().playing) return {};
    if (armed_.track != none) {
      auto h = song.head(armed_.track);
      if (!h.enabled || h.slot != armed_.slot) return {Status::Invalid};
      if (song.rows() >= maxRows || song.passes() >= maxPasses) return {Status::Full};
      if (song.transport().position && !song.seek(0)) return {Status::Busy};
    }
    song.play();
    if (armed_.track != none) {
      auto r = song.overdub(armed_.track);
      if (!r) {
        song.stop();
        return r;
      }
      disarm();
    }
    const auto t = song.transport();
    live.milliBpm = t.milliBpm;
    history.begin({t.frame, t.position, 0, t.milliBpm}, live, live.held.complete);
    // Continue from the middle of a stopped bar cannot manufacture a complete bar.
    if (t.position % bar) history.gap();
    started = true;
    return {};
  }

public:
  Take<Rows> kept;
  Opening opening{};
  // Construct after loading an idle score. Keep the owner alive while its
  // callbacks are attached. A saved performance supplies explicit settings.
  Performance(Sequencer &seq, Ports musicalInputs, Sink out = {}, bool includeScore = false)
      : song(seq), output(out), musical(musicalInputs), settings_(Settings::fresh(musicalInputs)),
        printScore(includeScore) {
    live.settings = settings_;
    attach();
  }
  Performance(const Performance &) = delete;
  Performance &operator=(const Performance &) = delete;
  ~Performance() { song.attach(output); }

  Applied read() const { return {settings_, song.transport(), armed_, panic_, revision}; }
  Result configure(Settings next) {
    if (next.start > RecordStart::FirstNote || next.follow < -1 || next.follow > 15 ||
        next.remote < -1 || next.remote > 15 || (next.transmit & portBit(next.follow)) ||
        ((next.monitor | next.record) & ~musical))
      return {Status::Invalid};
    if (song.transport().recorder >= 0 || armed_.track != none) return {Status::Busy};
    if (next.follow != settings_.follow) song.tempo(song.transport().milliBpm);
    live.settings = settings_ = next;
    ++revision;
    attach();
    return {};
  }
  Result record(unsigned track) {
    if (panic_ || song.transport().freeTake) return {Status::Busy};
    if (song.transport().recorder >= 0) {
      song.endTake();
      return {};
    }
    if (armed_.track != none) {
      disarm();
      return {};
    }
    if (track >= tracks || !settings_.record) return {Status::Invalid};
    if (song.transport().playing) return song.overdub(track);
    auto h = song.head(track);
    if (!h.enabled) return {Status::Invalid};
    if (song.rows() >= maxRows || song.passes() >= maxPasses) return {Status::Full};
    armed_ = {int(track), h.slot};
    return {};
  }
  Result play() { return start(false); }
  void stop() {
    disarm();
    rewind();
  }
  void panic() {
    disarm();
    panic_ = true;
    rewind(true);
    live = {};
    live.settings = settings_;
  }
  void resumeInput() { panic_ = false; }
  Result scene(int slot) {
    if (panic_ || !song.transport().playing) return {Status::Busy};
    return song.request({Op::Scene, {0, slot}, When::NextBar});
  }
  Result one() {
    if (!song.transport().playing) return {Status::Busy};
    if (song.transport().position % bar) history.gap();
    song.markOne();
    return {};
  }
  // Source is a logical musical endpoint, never the control panel.
  Result input(Midi m) {
    if (panic_) return {Status::Busy};
    if (m.status < 128 || m.a > 127 || m.b > 127 || m.source >= 16) return {Status::Invalid};
    if (m.status == 248) {
      if (settings_.follow != m.source) return {Status::Cancelled};
      return song.input(Input::Clock, m);
    }
    if (m.status >= 240) {
      if (settings_.remote != m.source) return {Status::Cancelled};
      switch (m.status) {
      case 250:
        return start(true);
      case 251:
        return start(false);
      case 252:
        disarm();
        started = false;
        return song.input(Input::Clock, m);
      case 242:
        return song.input(Input::Clock, m);
      default:
        return {Status::Invalid};
      }
    }
    const auto bit = portBit(m.source);
    const bool routed = settings_.record & bit;
    Result result;
    if (routed && armed_.track != none && settings_.start == RecordStart::FirstNote && m.on())
      result = play();
    // Monitoring and recording are independent branches. The overdub itself
    // emits nothing until a subsequent lap, even for the triggering chord.
    if (settings_.monitor & bit) song.input(Input::Monitor, m);
    if (!routed || !result) return result;
    const auto t = song.transport();
    tap(Gesture::midi({t.frame, t.position, m, Port::Direct, 0, 0}));
    return song.input(Input::Record, m);
  }
  Window inspect() const { return history.inspect(); }
  Window keepEight() { return history.recover(kept, opening); }
  void missing() { history.gap(); }
};
} // namespace mini
