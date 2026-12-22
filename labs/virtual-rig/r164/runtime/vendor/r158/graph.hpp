// R158. One dispatch owner. Transport callbacks borrow their arguments only for this call.
#pragma once
#include "maps.hpp"
#include <cstring>
namespace r158 {
using Byte = uint8_t;
using Key = uint32_t;
using Frame = uint64_t;
using midi::bit;
using midi::Event;
using midi::Mask;
constexpr unsigned ports = 16, links = 32, frames = 48, holds = 96, shelves = 4;
constexpr Byte none = 255;
constexpr unsigned length(Byte s) {
  if (s < 0x80)
    return 0;
  if (s < 0xf0)
    return (s & 0xe0) == 0xc0 ? 2 : 3;
  if (s == 0xf1 || s == 0xf3)
    return 2;
  if (s == 0xf2)
    return 3;
  return s == 0xf6 || s >= 0xf8 ? 1 : 0;
}
inline bool valid(Event e) {
  auto n = length(e.status);
  return n && e.a < 128 && e.b < 128 && (n >= 2 || !e.a) && (n >= 3 || !e.b);
}
enum Cap : Byte {
  Keys = 1,
  MidiOut = 2,
  Panel = 4,
  Capture = 8,
  Playback = 16,
  Read = 32,
  Write = 64
};
enum class Path : Byte { Virtual, UsbHost, UsbDevice, Din, Web, OS, File, Board };
enum class Code : Byte {
  Ok,
  Absent,
  Permission,
  HostRole,
  Format,
  Bandwidth,
  Memory,
  Deadline,
  Unsupported,
  Conflict,
  Full,
  Cycle,
  Invalid,
  Stale,
  Busy,
  Muted,
  IO,
  Held
};
inline const char *reason(Code c) {
  constexpr const char *names[] = {
      "ready",   "absent",   "permission",  "host role",     "format",   "bandwidth",
      "memory",  "deadline", "unsupported", "already bound", "capacity", "feedback loop",
      "invalid", "stale",    "busy",        "panic",         "I/O",      "release first"};
  return unsigned(c) < sizeof(names) / sizeof(*names) ? names[unsigned(c)] : "unknown";
}
struct Ticket {
  Key key{};
  uint32_t generation{};
};
struct Info {
  Key key{}; // stable project role, never USB address
  Byte caps{};
  Path path{};
  uint32_t group{}; // same nonzero return path on otherwise distinct ports
  uint32_t rate = 48000;
  Code blocked{}; // transport admission, e.g. permission or missing host role
};
struct IO {
  void *user{};
  bool (*send)(void *, const Event &){};              // raw MIDI or panel feedback
  bool (*pull)(void *, Frame, unsigned, int16_t *){}; // stereo S16
  bool (*push)(void *, Frame, unsigned, const int16_t *){};
  bool (*file)(void *, bool write, uint32_t offset, Byte *,
               unsigned){}; // exact selected object range
  void (*reset)(void *){};  // purge transport queues and DSP history
};
struct Player {
  void *user{};
  bool (*music)(void *, Byte cable, const Event &){}; // neutral events, including System
  bool (*panel)(void *, Key, const Event &){};        // raw protocol, separate from music
  void (*lost)(void *, Key, Frame){};                 // panel release and repaint owner
  void (*panic)(void *, Frame){};
  void (*effect)(void *, Key, Byte program, Frame, unsigned, int32_t *){}; // wide stereo after sum
  Code (*admit)(void *, Mask enabled, Mask programs){}; // pure budget/availability test
  void (*silent)(void *, Byte, const Event &){};
};
struct Port {
  Key key{};
  Byte caps{};
  midi::Input in{};
  midi::Output out{};
  Mask thru{}, thruSystem{}; // bits indexed by destination port, not by MIDI channel
  Byte effect{};             // playback insert, 0 bypass, 1..16 supplied by player
};
struct Zone {
  Byte low = 0, high = 127;
  int8_t transpose = 0;
  Byte velocity = 127;
  bool pass(Event &e) const {
    const auto op = e.status & 240;
    if (op != 0x80 && op != 0x90 && op != 0xa0)
      return true;
    const int pitch = int(e.a) + transpose;
    if (e.a < low || e.a > high || pitch < 0 || pitch > 127)
      return false;
    e.a = Byte(pitch);
    if (op == 0x90 && e.b)
      e.b = Byte(1 + (e.b - 1) * velocity / 127);
    return true;
  }
};
struct Link {
  Byte from{}, to{}, sideIn{}, sideOut{};
  int16_t gain = 256; // signed Q8, -1..1
};
struct Project {
  uint32_t rate = 48000;
  Mask enabled = 1; // 1-based slot numbers. Factory kit is slot 10.
  Byte count{}, routes{};
  Byte store[shelves]{none, none, none, none};
  Port port[ports]{};
  Zone zone[16]{};
  Byte find(Key key) const {
    for (Byte i = 0; i < count && i < ports; ++i)
      if (port[i].key == key)
        return i;
    return none;
  }
  Byte add(Key key, Byte caps) {
    if (!key || count >= ports || find(key) != none)
      return none;
    auto &p = port[count];
    p = {};
    p.key = key;
    p.caps = caps;
    if (caps & Keys)
      p.in = midi::Input::factory();
    return count++;
  }
  bool stereo(Byte from, Byte to, int16_t gain = 256) {
    if (routes > links - 2)
      return false;
    audio[routes++] = {from, to, 0, 0, gain};
    audio[routes++] = {from, to, 1, 1, gain};
    return true;
  }
  Link audio[links]{};
};

struct Activity {
  Mask rx{}, tx{};
  bool rxSystem{}, txSystem{};
};
struct View {
  Info info{};
  Ticket ticket{};
  Code state = Code::Absent;
  Activity activity{};
};
struct Stats {
  uint32_t received{}, internal{}, sent{}, releases{}, refused{}, overruns{}, clips{}, xruns{};
};
constexpr bool has(Byte value, Byte flags) { return (value & flags) == flags; }
constexpr bool capsOK(Byte v) {
  return v && v < 128 && !has(v, Panel | Keys) && (!(v & Write) || (v & Read));
}
constexpr Mask at(unsigned i) { return bit(i + 1); }

// Each project entry is one duplex cable, audio pair, store, or a combination.
// Audit both music and audio return paths, including absent peers and aliases.
inline Code validate(const Project &p, const uint32_t *groups = nullptr) {
  if (!p.rate || p.count > ports || p.routes > links)
    return Code::Invalid;
  for (auto &z : p.zone)
    if (z.high > 127 || z.low > z.high || !z.velocity || z.velocity > 127 || z.transpose == -128)
      return Code::Invalid;
  for (auto i : p.store)
    if (i != none && (i >= p.count || !(p.port[i].caps & Read)))
      return Code::Invalid;
  Mask midiEdges[ports]{}, audioEdges[ports]{}, aliases[ports]{};
  for (unsigned i = 0; i < p.count; ++i) {
    auto &a = p.port[i];
    if (!a.key || p.find(a.key) != i || !capsOK(a.caps) || a.effect > 16 ||
        (a.effect && !(a.caps & Playback)))
      return Code::Invalid;
    Mask ins = a.in.system, outs = a.out.system;
    for (unsigned n = 0; n < 16; ++n) {
      ins |= a.in.cables[n];
      if (a.out.channels[n])
        outs |= bit(n + 1);
    }
    if ((!(a.caps & Keys) && (ins || a.thru || a.thruSystem)) || (!(a.caps & MidiOut) && outs) ||
        ((a.caps & Panel) && outs))
      return Code::Invalid;
    for (unsigned j = 0; j < ports; ++j) {
      bool direct = (a.thru | a.thruSystem) & at(j);
      if (j >= p.count) {
        if (direct)
          return Code::Invalid;
        continue;
      }
      auto &b = p.port[j];
      if (i == j || (groups && groups[i] && groups[i] == groups[j]))
        aliases[i] |= at(j);
      if (direct && (!(b.caps & MidiOut) || (b.caps & Panel)))
        return Code::Invalid;
      if (direct || (a.in.system & b.out.system))
        midiEdges[i] |= at(j);
      for (unsigned n = 0; n < 16; ++n)
        if (b.out.channels[n])
          for (auto mask : a.in.cables)
            if (mask & bit(n + 1)) {
              midiEdges[i] |= at(j);
              break;
            }
    }
  }
  for (unsigned i = 0; i < p.routes; ++i) {
    auto &a = p.audio[i];
    if (a.from >= p.count || a.to >= p.count || !(p.port[a.from].caps & Capture) ||
        !(p.port[a.to].caps & Playback) || a.sideIn > 1 || a.sideOut > 1 || a.gain < -256 ||
        a.gain > 256)
      return Code::Invalid;
    audioEdges[a.from] |= at(a.to);
  }
  for (auto edges : {midiEdges, audioEdges}) {
    for (unsigned k = 0; k < p.count; ++k)
      for (unsigned i = 0; i < p.count; ++i)
        if (edges[i] & aliases[k])
          edges[i] |= edges[k];
    for (unsigned i = 0; i < p.count; ++i)
      if (edges[i] & aliases[i])
        return Code::Cycle;
  }
  return Code::Ok;
}

class Graph {
  struct Live {
    Info info{};
    IO io{};
    uint32_t generation{};
    Mask pedal{}, touched{}, debt{};
    Byte nextReset{};
  } live[ports]{};
  // Only the ingress boundary remembers physical key downs. Never add a
  // sender, channel or voice handle to an event on an internal cable.
  struct Press {
    Byte i, ch, key;
  } down[holds]{};
  unsigned used{};
  Project project{};
  Player player;
  uint32_t serial{}, revision_{};
  Frame now{}, audioEnd{};
  bool paused{}, busy{};
  struct Lock {
    bool &b;
    explicit Lock(bool &v) : b(v) { b = true; }
    ~Lock() { b = false; }
  };
  Stats counters{};
  Code reject(Code c) {
    ++counters.refused;
    return c;
  }
  Byte index(Ticket t) const {
    Byte i = project.find(t.key);
    return i != none && t.generation && live[i].generation == t.generation ? i : none;
  }
  bool ready(unsigned i) const {
    return i < project.count && live[i].generation && live[i].info.blocked == Code::Ok;
  }
  Code check(Ticket t, Byte caps, Byte &i) const {
    i = index(t);
    if (i == none)
      return Code::Stale;
    if (!ready(i))
      return live[i].info.blocked;
    if (!has(project.port[i].caps, caps))
      return Code::Unsupported;
    return Code::Ok;
  }
  static void clearActivity(Port &p) {
    p.in.active = p.out.active = 0;
    p.in.systemActive = p.out.systemActive = false;
  }
  bool send(unsigned i, Event e) {
    auto &v = live[i];
    if (e.status < 0xf0)
      v.touched |= bit(1 + (e.status & 15));
    if (!v.io.send(v.io.user, e))
      return false;
    ++counters.sent;
    return true;
  }
  // A disconnected receiver may still be powered. On a confirmed return
  // retire its old channels before the next note. Never replay a held key.
  bool settle(unsigned i) {
    auto &v = live[i];
    if (!ready(i) || !v.debt)
      return true;
    for (unsigned n = 1; n <= 16; ++n)
      if (v.debt & bit(n)) {
        constexpr Byte resetCC[] = {64, 120, 123};
        while (v.nextReset < 3) {
          auto cc = resetCC[v.nextReset];
          if (!v.io.send(v.io.user, {now, Byte(0xb0 + n - 1), cc, 0}))
            return false;
          ++counters.sent;
          ++v.nextReset;
        }
        v.nextReset = 0;
        v.debt &= ~bit(n);
      }
    return true;
  }
  void emergency() {
    paused = true;
    used = 0;
    if (player.panic)
      player.panic(player.user, now);
    for (unsigned i = 0; i < project.count; ++i) {
      auto &v = live[i];
      v.pedal = 0;
      clearActivity(project.port[i]);
      if (ready(i) && v.io.reset)
        v.io.reset(v.io.user);
      v.nextReset = 0;
      v.debt |= v.touched;
      v.touched = 0;
      settle(i);
    }
  }
  Code failure() {
    ++counters.overruns;
    emergency();
    return reject(Code::IO);
  }
  bool deliver(Byte cable, Event e) {
    if (!project.zone[cable - 1].pass(e))
      return true;
    ++counters.internal;
    if (player.silent && e.status < 0xf0 && !(project.enabled & bit(cable)))
      player.silent(player.user, cable, e);
    if (player.music && (e.status >= 0xf0 || (project.enabled & bit(cable))) &&
        !player.music(player.user, cable, e))
      return false;
    bool ok = true;
    for (Byte i = 0; i < project.count && ok; ++i)
      if (ready(i)) {
        auto &p = project.port[i];
        p.out.route(cable, e, [&](Event msg) {
          if (ok)
            ok = send(i, msg);
        });
      }
    return ok;
  }
  bool dispatch(Byte i, Event e) {
    auto &p = project.port[i];
    bool ok = true;
    p.in.receive(
        e,
        [&](unsigned c, Event msg) {
          if (ok)
            ok = deliver(Byte(c), msg);
        },
        [&](Event msg) {
          midi::each(msg.status >= 0xf0 ? p.thruSystem : p.thru, [&](unsigned d) {
            if (ok && ready(d - 1))
              project.port[d - 1].out.emit(msg, [&](Event m) { ok = send(d - 1, m); });
          });
        },
        p.thruSystem != 0);
    return ok;
  }
  bool track(Byte i, Event e) {
    Byte op = e.status & 240, ch = e.status & 15;
    if (op == 0x90 && e.b) {
      if (used == holds)
        return false;
      down[used++] = {i, ch, e.a};
    } else if (op == 0x80 || op == 0x90) {
      for (unsigned j = 0; j < used; ++j) {
        const auto &v = down[j];
        if (v.i == i && v.ch == ch && v.key == e.a) {
          remove(j);
          break;
        }
      }
    } else if (op == 0xb0) {
      if (e.a == 64) {
        if (e.b >= 64)
          live[i].pedal |= bit(ch + 1);
        else
          live[i].pedal &= ~bit(ch + 1);
      }
      if (e.a == 120 || e.a == 123) {
        for (unsigned j = used; j; --j)
          if (down[j - 1].i == i && down[j - 1].ch == ch)
            remove(j - 1);
      }
      if (e.a == 121)
        live[i].pedal &= ~bit(ch + 1);
    }
    return true;
  }
  void remove(unsigned j) {
    --used;
    for (; j < used; ++j)
      down[j] = down[j + 1];
  }
  bool changesHeld(const Project &p) const {
    for (unsigned i = 0; i < project.count; ++i) {
      Mask channels = live[i].pedal;
      for (unsigned j = 0; j < used; ++j)
        if (down[j].i == i)
          channels |= bit(down[j].ch + 1);
      if (!channels)
        continue;
      const auto &old = project.port[i], &next = p.port[i];
      if (old.thru != next.thru)
        return true;
      Mask paths = 0;
      for (unsigned ch = 0; ch < 16; ++ch)
        if (channels & bit(ch + 1)) {
          if (old.in.cables[ch] != next.in.cables[ch])
            return true;
          paths |= old.in.cables[ch];
        }
      if ((p.enabled ^ project.enabled) & paths)
        return true;
      for (unsigned j = 0; j < 16; ++j)
        if (paths & bit(j + 1)) {
          auto &a = project.zone[j], &b = p.zone[j];
          if (a.low != b.low || a.high != b.high || a.transpose != b.transpose)
            return true;
          for (unsigned d = 0; d < ports; ++d)
            if ((d < project.count ? project.port[d].out.channels[j] : 0) !=
                (d < p.count ? p.port[d].out.channels[j] : 0))
              return true;
        }
    }
    return false;
  }

public:
  explicit Graph(Player callbacks = {}, uint32_t rate = 48000) : player(callbacks) {
    project.rate = rate;
  }
  Graph(const Graph &) = delete;
  Graph &operator=(const Graph &) = delete;
  const Project &patch() const { return project; }
  const Stats &stats() const { return counters; }
  uint32_t revision() const { return revision_; }
  bool blocks(const Project &p) const { return changesHeld(p); }
  bool muted() const { return paused; }
  unsigned held() const { return used; }
  // stage a complete candidate outside this object, commit between callbacks
  Code apply(const Project &p) {
    if (busy)
      return Code::Busy;
    Lock guard(busy);
    if (p.rate != project.rate)
      return reject(Code::Format);
    uint32_t groups[ports]{};
    for (unsigned i = 0; i < project.count; ++i) {
      if (live[i].generation || live[i].debt) {
        if (i >= p.count || p.port[i].key != project.port[i].key ||
            p.port[i].caps != project.port[i].caps)
          return reject(Code::Conflict);
        groups[i] = live[i].info.group;
      }
    }
    auto code = validate(p, groups);
    if (code != Code::Ok)
      return reject(code);
    if (changesHeld(p))
      return reject(Code::Held);
    Mask programs = 0;
    for (unsigned i = 0; i < p.count; ++i)
      programs |= bit(p.port[i].effect);
    if (programs && (!player.effect || !player.admit))
      return reject(Code::Unsupported);
    if (player.admit && (code = player.admit(player.user, p.enabled, programs)) != Code::Ok)
      return reject(code);
    project = p;
    for (auto &port : project.port)
      clearActivity(port);
    ++revision_;
    return Code::Ok;
  }
  View view(Key key) const {
    auto i = project.find(key);
    if (i == none)
      return {};
    auto &p = project.port[i];
    auto &v = live[i];
    return {v.generation ? v.info : Info{key, p.caps},
            {key, v.generation},
            v.generation ? v.info.blocked : Code::Absent,
            {p.in.active, p.out.active, p.in.systemActive, p.out.systemActive}};
  }
  void clearLights() {
    for (auto &p : project.port)
      clearActivity(p);
  }
  Code attach(Info info, IO io, Ticket &ticket) {
    if (busy)
      return Code::Busy;
    Lock guard(busy);
    if (!info.key || !capsOK(info.caps) || info.path > Path::Board || info.blocked > Code::Held)
      return reject(Code::Invalid);
    auto i = project.find(info.key);
    const bool fresh = i == none;
    if (!fresh && live[i].generation)
      return reject(Code::Conflict);
    if (!fresh && !has(info.caps, project.port[i].caps))
      return reject(Code::Unsupported);
    if (serial == UINT32_MAX || (fresh && project.count == ports))
      return reject(Code::Full);
    auto need = fresh ? info.caps : project.port[i].caps;
    if (info.blocked == Code::Ok) {
      if ((need & (Capture | Playback)) && info.rate != project.rate)
        info.blocked = Code::Format;
      else if (((need & MidiOut) && !io.send) || ((need & Capture) && !io.pull) ||
               ((need & Playback) && !io.push) || ((need & Read) && !io.file) ||
               ((need & Panel) && !player.panel))
        info.blocked = Code::Unsupported;
    }
    if (fresh)
      i = project.add(info.key, need);
    uint32_t groups[ports]{};
    for (unsigned j = 0; j < project.count; ++j)
      groups[j] = live[j].info.group;
    groups[i] = info.group;
    const auto result = validate(project, groups);
    if (result != Code::Ok) {
      if (fresh)
        project.port[--project.count] = {};
      return reject(result);
    }
    auto &v = live[i];
    v.info = info;
    v.io = io;
    v.generation = ++serial;
    ticket = {info.key, serial};
    clearActivity(project.port[i]);
    ++revision_;
    if (info.blocked != Code::Ok)
      return reject(info.blocked);
    if (!settle(i))
      return failure();
    return Code::Ok;
  }
  Code receive(Ticket t, Event e) {
    if (busy)
      return Code::Busy;
    Lock guard(busy);
    Byte i;
    Code code = check(t, 0, i);
    if (code != Code::Ok || e.time < now)
      return reject(code == Code::Ok ? Code::Stale : code);
    if (!valid(e))
      return reject(Code::Invalid);
    auto caps = project.port[i].caps;
    if (!(caps & (Panel | Keys)))
      return reject(Code::Unsupported);
    now = e.time;
    if (caps & Panel)
      return player.panel(player.user, t.key, e) ? Code::Ok : failure();
    if (paused)
      return reject(Code::Muted);
    ++counters.received;
    if (!track(i, e)) {
      ++counters.overruns;
      emergency();
      return reject(Code::Full);
    }
    return dispatch(i, e) ? Code::Ok : failure();
  }
  // Sequencer / surface / Lua events start inside the rig, already neutral.
  Code play(Byte cable, Event e) {
    if (busy)
      return Code::Busy;
    Lock guard(busy);
    if (paused)
      return reject(Code::Muted);
    if (!bit(cable) || !valid(e) || (e.status < 0xf0 && (e.status & 15)))
      return reject(Code::Invalid);
    if (e.time < now)
      return reject(Code::Stale);
    now = e.time;
    return deliver(cable, e) ? Code::Ok : failure();
  }
  Code feedback(Ticket t, Event e) {
    if (busy)
      return Code::Busy;
    Lock guard(busy);
    Byte i;
    auto code = check(t, Panel | MidiOut, i);
    if (code != Code::Ok)
      return reject(code);
    if (!valid(e))
      return reject(Code::Invalid);
    if (e.time < now)
      return reject(Code::Stale);
    now = e.time;
    return live[i].io.send(live[i].io.user, e) ? Code::Ok : reject(Code::Busy);
  }
  Code detach(Ticket t, Frame atFrame) {
    if (busy)
      return Code::Busy;
    Lock guard(busy);
    const Byte i = index(t);
    if (i == none || atFrame < now)
      return reject(Code::Stale);
    now = atFrame;
    auto &v = live[i];
    const bool wasLive = ready(i);
    v.generation = 0;
    v.debt |= v.touched;
    v.touched = 0;
    bool ok = true;
    for (unsigned j = 0; j < used;) {
      auto x = down[j];
      if (x.i != i) {
        ++j;
        continue;
      }
      remove(j);
      ++counters.releases;
      if (ok)
        ok = dispatch(i, {now, Byte(0x80 | x.ch), x.key, 0});
    }
    midi::each(v.pedal, [&](unsigned ch) {
      if (ok)
        ok = dispatch(i, {now, Byte(0xb0 + ch - 1), 64, 0});
    });
    if (wasLive && (project.port[i].caps & Panel) && player.lost)
      player.lost(player.user, t.key, now);
    if (wasLive && v.io.reset)
      v.io.reset(v.io.user);
    auto debt = v.debt;
    v = {};
    v.debt = debt;
    clearActivity(project.port[i]);
    ++revision_;
    return ok ? Code::Ok : failure();
  }
  Code panic(Frame frame) {
    if (busy)
      return Code::Busy;
    Lock guard(busy);
    if (frame > now)
      now = frame;
    emergency();
    return Code::Ok;
  }
  Code resume(Frame frame) {
    if (busy)
      return Code::Busy;
    Lock guard(busy);
    if (frame < now)
      return reject(Code::Stale);
    now = frame;
    for (unsigned i = 0; i < project.count; ++i)
      if (!settle(i))
        return reject(Code::Busy);
    if (paused && frame > audioEnd)
      audioEnd = frame;
    paused = false;
    return Code::Ok;
  }
  Code access(Ticket t, bool write, uint32_t offset, Byte *bytes, unsigned size) {
    if (busy)
      return Code::Busy;
    Lock guard(busy);
    Byte i;
    Code code = check(t, write ? Write : Read, i);
    if (code != Code::Ok)
      return reject(code);
    if (!bytes || !size || size > UINT32_MAX - offset)
      return reject(Code::Invalid);
    return live[i].io.file(live[i].io.user, write, offset, bytes, size) ? Code::Ok : reject(Code::IO);
  }
  Ticket storage(unsigned shelf) const {
    if (shelf >= shelves || project.store[shelf] >= project.count)
      return {};
    return view(project.port[project.store[shelf]].key).ticket;
  }

  struct Audio {
    int16_t source[ports][2 * frames]{}, out[2 * frames]{};
    int32_t sum[2 * frames]{};
    Mask missedIn{}, missedOut{};
  };
  // Pull each connected source once. Sum before the playback insert and
  // saturate only at S16 delivery. Missing capture never repeats old samples.
  Code render(Frame start, unsigned n, Audio &work) {
    if (busy)
      return Code::Busy;
    Lock guard(busy);
    if (!n || n > frames || start > UINT64_MAX - n)
      return reject(Code::Invalid);
    if (start < audioEnd)
      return reject(Code::Stale);
    audioEnd = start + n;
    if (start > now)
      now = start;
    work.missedIn = work.missedOut = 0;
    Mask taken = 0;
    for (unsigned i = 0; i < project.count; ++i) {
      auto &dst = live[i];
      auto &p = project.port[i];
      if (!(p.caps & Playback) || !ready(i))
        continue;
      std::memset(work.sum, 0, n * 2 * sizeof(int32_t));
      if (!paused) {
        for (unsigned j = 0; j < project.routes; ++j) {
          auto &route = project.audio[j];
          if (route.to != i || !ready(route.from))
            continue;
          const unsigned k = route.from;
          auto &src = live[k];
          auto *buf = work.source[k];
          if (!(taken & at(k))) {
            taken |= at(k);
            if (!src.io.pull(src.io.user, start, n, buf)) {
              work.missedIn |= at(k);
              ++counters.xruns;
              std::memset(buf, 0, n * 2 * sizeof(int16_t));
            }
          }
          for (unsigned f = 0; f < n; ++f)
            work.sum[2 * f + route.sideOut] += int32_t(buf[2 * f + route.sideIn]) * route.gain / 256;
        }
        if (p.effect)
          player.effect(player.user, p.key, p.effect, start, n, work.sum);
      }
      for (unsigned j = 0; j < n * 2; ++j) {
        int32_t x = work.sum[j];
        if (x > 32767 || x < -32768)
          ++counters.clips;
        work.out[j] = x > 32767 ? 32767 : x < -32768 ? -32768 : int16_t(x);
      }
      if (!dst.io.push(dst.io.user, start, n, work.out)) {
        work.missedOut |= at(i);
        ++counters.xruns;
      }
    }
    return work.missedIn || work.missedOut ? Code::IO : Code::Ok;
  }
};
} // namespace r158
