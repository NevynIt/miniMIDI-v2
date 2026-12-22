#pragma once
#include "../performance/controls.hpp"

// Single writer. No clock, device discovery, audio engine or transport thread
// here. Each attached controller (including a screen) has its own Surface.
namespace apc {
using Frame = uint64_t;
using live::byte;
enum class Path : byte { Keys, Pads, Focus, Preview, Sustain };
struct Event {
  Frame frame;
  Path path;
  // Bit i addresses performance column i. The host maps columns to its own
  // slots. A dry tap skips the row's insert. Preview is a timed one-shot.
  byte row, wet, dry;
  byte status, a, b;
  // Snapshot of the Live source and sink insert IDs at attack.
  uint32_t inserts;
  int sourceFX() const { return (inserts >> 24) & 7; }
  int sinkFX(unsigned t) const { return t < 8 ? (inserts >> (3 * t)) & 7 : 0; }
};
using Send = void (*)(void *, const Event &);

struct State {
  live::Song song{};
  live::DrumRoles roles = live::factoryRoles;
  bool playing = false, paused = false, recording = false, panic = false;
  byte armed = 0;
  int monitor = 0;
  uint32_t silence = 0, fullSteps = 0;
  // The host updates step at its own clock edges, and calls boundary on a
  // quantized launch. No second transport runs in the surface.
  static constexpr int none = -3, halt = -2;
  struct Cursor {
    int pending = none, step = 0;
    bool secondHalf = false; // round recording to the nearest sixteenth
  };
  Cursor cursor[8]{};

  void launch(int tr, int slot) {
    auto &c = cursor[tr];
    if (playing) {
      c.pending = slot < 0 ? halt : slot;
      return;
    }
    start(tr, slot);
  }
  void start(int tr, int slot) {
    song.stopped[tr] = slot < 0;
    if (slot >= 0)
      song.slot[tr] = byte(slot);
    cursor[tr] = {};
  }
  void boundary() {
    for (int i = 0; i < 8; ++i)
      if (cursor[i].pending != none)
        start(i, cursor[i].pending);
  }
  void stop() {
    playing = paused = recording = false;
    for (auto &c : cursor)
      c = {};
  }
  bool same(const State &other) const {
    if (playing != other.playing || paused != other.paused ||
        panic != other.panic || armed != other.armed ||
        recording != other.recording || monitor != other.monitor ||
        silence != other.silence || fullSteps != other.fullSteps)
      return false;
    for (int i = 0; i < 8; ++i)
      if (cursor[i].pending != other.cursor[i].pending ||
          cursor[i].step != other.cursor[i].step ||
          cursor[i].secondHalf != other.cursor[i].secondHalf)
        return false;
    return !memcmp(&song, &other.song, sizeof song) &&
           !memcmp(&roles, &other.roles, sizeof roles);
  }
  void panicNow() {
    stop();
    panic = true;
    ++silence;
  }
};

// Return nullptr on acceptance, or a short reason. Called synchronously before
// feedback. Keep the prior graph intact on refusal. MIDI release never waits.
using Apply = const char *(*)(void *, Frame, const State &, const State &);
template <int Slots> struct Project : State, live::Storage<Slots> {
  State before{}; // single shared rollback area, never on an MCU stack
  Apply apply = nullptr;
  void *context = nullptr;
};
using Performance = Project<8>;

// Optional R135 directory cursor per controller. The host supplies the
// directory and publishes its applied item and focus with the R135 lamp word.
struct Library {
  void (*gestureFn)(void *, r135::Key, int) = nullptr;
  void *context = nullptr;
  unsigned bank = 0, lights = 0;
  void gesture(r135::Key key, int value = 0) {
    if (gestureFn)
      gestureFn(context, key, value);
  }
};

namespace detail {
struct Timeline {
  State &s;
  const State &transport() const { return s; }
  struct Head {
    int slot;
    bool enabled;
    int position, pending;
  };
  Head head(int t) const {
    return {s.song.slot[t], !s.song.stopped[t], s.cursor[t].step,
            s.cursor[t].pending};
  }
  void stop() { s.stop(); }
  void pause() {
    s.playing = false;
    s.paused = true;
  }
  void play() {
    s.playing = true;
    s.paused = false;
  }
  void tempo(int milliBpm) { s.song.tempo = byte(milliBpm / 1000); }
};

struct Route {
  Path path = Path::Keys;
  byte row = 0, wet = 0, dry = 0;
  bool down = false;
  uint32_t inserts = 0;
};
struct Port {
  State &state;
  Timeline seq{state};
  live::Song &song = state.song;
  live::DrumRoles &roles = state.roles;
  bool &recording = state.recording, &panic = state.panic;
  int &monitor = state.monitor;
  byte &armed = state.armed;
  uint32_t &fullSteps = state.fullSteps;
  static constexpr int noChange = State::none, pendingStop = State::halt,
                       stepTicks = 1;

  Library library;
  Send send;
  void *context;
  Frame frame = 0;
  uint32_t frames = 0; // original Live uses a wrapping 48 kHz gesture clock
  int pad = 0;
  byte offStatus = 128, offVelocity = 0;
  bool pedal = false;
  Route keys[128]{}, pads[40]{};
  byte padPitch[40]{};
  Port(State &s, Send callback, void *owner)
      : state(s), send(callback), context(owner) {}

  void quiet() { ++state.silence; }
  void rebuild() {
    armed = 0;
    recording = false;
  }
  // The host sees the complete applied edit in Apply, including multi-step
  // paste and macro recall. Never push intermediate graph changes.
  void sync(int, int, int) {}
  void wire() {}
  void launch(int t, int p) { state.launch(t, p); }
  bool cancelLaunch(int t) {
    state.cursor[t].pending = noChange;
    return true;
  }
  void capture(int t, int n, int v) {
    if (!recording || !(armed & (1 << t)))
      return;
    const int p = song.slot[t];
    auto &cursor = state.cursor[t];
    if (unsigned(cursor.step) >= 32 || unsigned(p) >= 5)
      return;
    const int k = (cursor.step + cursor.secondHalf) % 32;
    live::Step hit{byte(n), byte(v)};
    if (t)
      song.clip[t][p].steps[k] = hit;
    else {
      auto hits = song.hits(t, p, k);
      if (hits.put(hit, false))
        song.setHits(p, k, hits);
      else
        ++fullSteps;
    }
  }
  Route route(Path path, int row, int tr = -1) const {
    auto &a = song.midi;
    uint32_t inserts = uint32_t(a.source[row]) << 24;
    for (int i = 0; i < 8; ++i)
      inserts |= uint32_t(a.sink[i]) << (3 * i);
    if (tr < 0)
      return {path, byte(row), a.wet[row], a.dry[row], true, inserts};
    byte mask = byte(1 << tr);
    bool dry = a.original(row, tr);
    if (!a.connected(row, tr))
      inserts &= 0xffffffu;
    return {path, byte(row), byte(dry ? 0 : mask), byte(dry ? mask : 0),
            true, inserts};
  }
  void emit(Route r, int status, int a, int b) {
    if (send)
      send(context, {frame, r.path, r.row, r.wet, r.dry, byte(status), byte(a),
                     byte(b), r.inserts});
  }
  void release(Route &r, int n, int status = 128, int value = 0) {
    if (r.down)
      emit(r, status, n, value);
    r = {};
  }
  void strike(Route &held, Route next, int n, int v) {
    release(held, n);
    if (!panic) {
      held = next;
      emit(held, 144, n, v);
    }
  }
  void focusedKey(int t, int n, int v, int row) {
    if (v)
      strike(keys[n], route(Path::Focus, row, t), n, v);
    else
      release(keys[n], n, offStatus, offVelocity);
  }
  void preview(int t, live::Step hit) {
    if (!panic && hit.vel)
      emit(route(Path::Preview, 2, t), 144, hit.key, hit.vel);
  }
  void sustain(int v) {
    pedal = v >= 64;
    emit({Path::Sustain, 0, 255, 0, true}, 176, 64, v);
  }
  void input(int row, int status, int n, int v) {
    if (status == 176 && n == 64) {
      sustain(v);
      return;
    }
    Route &held = row == 4 ? pads[pad] : keys[n];
    if (status != 144 || !v) {
      release(held, n, status, v);
      return;
    }
    if (row == 4)
      padPitch[pad] = byte(n);
    strike(held, route(row == 4 ? Path::Pads : Path::Keys, row), n, v);
    if (recording && !panic)
      for (int t = 0; t < 8; ++t)
        if (song.midi.connected(row, t))
          capture(t, n, v);
  }
  void retire(bool emitOff) {
    for (int n = 0; n < 128; ++n)
      if (emitOff)
        release(keys[n], n);
      else
        keys[n] = {};
    for (int i = 0; i < 40; ++i)
      if (emitOff)
        release(pads[i], padPitch[i]);
      else
        pads[i] = {};
    if (emitOff && pedal)
      sustain(0);
    pedal = false;
  }
};

struct Binding {
  Port m;
  static constexpr bool libraryControls = true;
  bool hasLibrary() const { return m.library.gestureFn != nullptr; }
  unsigned libraryLights() const { return m.library.lights; }
  int saveSlots;
  live::Snapshot *files;
  live::Rig *macros;
  byte &occupied;
  int &saveIndex, &saveVersion;
  template <int S>
  Binding(Project<S> &p, Send send, void *ctx)
      : m(p, send, ctx), saveSlots(S), files(p.files), macros(p.macros),
        occupied(p.occupied), saveIndex(p.saveIndex),
        saveVersion(p.saveVersion) {}
};
} // namespace detail

struct Feedback {
  std::array<byte, 4>
      lamps[55]; // USB-MIDI packets, omit first byte for raw MIDI
  byte keys[73]; // apc-key-25.setKeyLights, never MIDI
};

class Surface {
  State &state, &before;
  Apply &apply;
  void *&context;
  const uint32_t rate;
  uint32_t seen;
  bool online = true;
  void clear(bool release) {
    panel.m.retire(release);
    panel.clearGestures();
  }
  bool advance(Frame f) {
    if (!online || f < panel.m.frame || !rate)
      return false;
    panel.m.frame = f;
    panel.m.frames = uint32_t(f / rate * 48000 + f % rate * 48000 / rate);
    if (seen != state.silence) {
      clear(false);
      seen = state.silence;
    }
    return true;
  }

public:
  live::Controls<detail::Binding> panel;
  template <int S>
  Surface(Project<S> &p, uint32_t sampleRate, Send send, void *ctx)
      : state(p), before(p.before), apply(p.apply), context(p.context),
        rate(sampleRate),
        seen(p.silence), panel{detail::Binding(p, send, ctx)} {
    memcpy(panel.pitches, live::roots, live::N);
    panel.focus(2);
  }
  Surface(const Surface &) = delete;
  Surface &operator=(const Surface &) = delete;
  Library &library() { return panel.m.library; }
  bool connected() const { return online; }
  bool disconnect(Frame f) {
    if (!advance(f))
      return false;
    if (panel.page == live::Library)
      panel.setPage(live::MIDI);
    clear(true);
    online = false;
    return true;
  }
  bool connect(Frame f) {
    if (online || f < panel.m.frame || !rate)
      return false;
    online = true;
    return advance(f);
  }
  bool input(Frame f, int cable, int status, int n, int v) {
    const bool browsing = !cable && panel.page == live::Library;
    if (unsigned(cable) > 1 || unsigned(n) > 127 || unsigned(v) > 127 ||
        (status != 144 && status != 128 && status != 176 &&
         !(browsing && status == 192)) ||
        !advance(f))
      return false;
    if (status == 176) {
      if (!cable && (n == 120 || n == 123)) {
        clear(true);
        return true;
      }
      if (!cable ? n != 64 && !(browsing && (n == 0 || n == 32))
                 : n < 48 || n > 55)
        return false;
    }
    if (cable && n < 40)
      panel.m.pad = n;
    panel.m.offStatus = status == 144 && !v ? 144 : 128;
    panel.m.offVelocity = status == 128 ? byte(v) : 0;
    // Most key edges don't touch the project. Roll back edits as one unit
    // including scene launches, routes and recording. Local focus stays local.
    const bool check =
        apply && (cable || state.recording || panel.stepPad >= 0);
    if (check)
      before = state;
    panel.event(cable, status, n, v);
    if (check && !state.same(before)) {
      if (auto reason = apply(context, f, before, state)) {
        state = before;
        panel.say(reason);
        return false;
      }
    }
    return true;
  }
  // One short USB-MIDI 1.0 event. Reject the wrong jack or CIN before
  // interpreting a note as a transport control.
  bool usb(Frame f, const std::array<byte, 4> &packet) {
    if ((packet[0] & 15) != (packet[1] >> 4))
      return false;
    return input(f, packet[0] >> 4, packet[1], packet[2], packet[3]);
  }
  bool feedback(Frame f, Feedback &out) {
    if (!advance(f))
      return false;
    for (int i = 0; i < 55; ++i)
      out.lamps[i] = live::panelPacket(i, panel.lamp(i));
    panel.keyLights(out.keys);
    return true;
  }
};

// Optional cache per physical output. Reset on port replacement. Interrupted
// sends resume at the first unaccepted lamp, with the newest applied values.
class Lamps {
  uint16_t sent[55]{};
  unsigned next = 0;

public:
  void reset() { *this = {}; }
  template <class Write>
  unsigned flush(const Feedback &f, Write write, unsigned budget = 55) {
    unsigned count = 0;
    for (unsigned i = 0; i < 55 && count < budget; ++i) {
      auto &b = f.lamps[next];
      auto value = uint16_t(b[1] * 256 + b[3]);
      if (sent[next] != value) {
        if (!write(b))
          break;
        sent[next] = value;
        ++count;
      }
      next = (next + 1) % 55;
    }
    return count;
  }
};
} // namespace apc
