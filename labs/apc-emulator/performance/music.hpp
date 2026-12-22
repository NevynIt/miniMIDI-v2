#pragma once
#include "../r68/drums.hpp"
#include "kit.hpp"
#ifdef APC_R135
#include "../r135/sound.hpp"
#endif
#ifdef APC_LIVE_SAMPLES
#include "../r101/r99/player.hpp"
#endif
#include "mini/sequencer.hpp"
#include "patchbay/engine.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>

// The musical owner only knows tracks, sources, buses and MIDI. In particular,
// selecting a column on a surface never changes a musical route.
namespace live {
namespace pb = patchbay;
using byte = uint8_t;
inline int limit(int x, int max = 127) { return std::clamp(x, 0, max); }
inline constexpr int N = 8, Rows = 5, Length = 32;
inline constexpr const char *names[] = {"Kit",  "Bass", "Reed",  "Pad",
                                        "Lead", "Bell", "Pluck", "Organ"};
inline constexpr const char *inputs[] = {"Keys", "Guest", "Seq", "USB", "Pads"};
inline constexpr const char *buses[] = {"Main", "Cue", "Print", "X in", "Y in"};
inline constexpr byte colours[] = {5, 9, 21, 49, 37, 53, 13, 29};
inline constexpr byte kitRoot = 60;
inline constexpr byte roots[] = {kitRoot, 38, 62, 50, 69, 74, 57, 65};
constexpr int maxHits = 4;
struct Step {
  byte key = 0, vel = 0;
};
struct Hits {
  Step notes[maxHits]{};
  int count = 0;
  int find(int key) const {
    for (int j = 0; j < count; ++j)
      if (drumIndex(notes[j].key) == drumIndex(key))
        return j;
    return -1;
  }
  bool put(Step a, bool removeMatch) {
    auto j = find(a.key);
    if (j >= 0 && removeMatch) {
      --count;
      for (; j < count; ++j)
        notes[j] = notes[j + 1];
      notes[count] = {};
    } else if (j >= 0)
      notes[j] = a;
    else if (count < maxHits)
      notes[count++] = a;
    else
      return false;
    return true;
  }
};
struct Clip {
  Step steps[Length];
};
struct Strip {
  byte volume = 86, pan = 64, x = 72, y = 64, program = 1, tone = 74,
       attack = 5, release = 42;
  byte mute = 0, solo = 0;
};
struct Matrix {
  byte wet[5]{}, dry[5]{}, source[8]{}, sink[8]{};
  bool connected(int row, int t) const {
    return (wet[row] | dry[row]) & (1 << t);
  }
  bool original(int row, int t) const { return dry[row] & (1 << t); }
  void toggle(int r, int t) {
    byte bit = 1 << t;
    if (connected(r, t)) {
      wet[r] &= ~bit;
      dry[r] &= ~bit;
    } else
      wet[r] |= bit;
  }
  void tap(int r, int t) {
    if (connected(r, t)) {
      wet[r] ^= 1 << t;
      dry[r] ^= 1 << t;
    }
  }
};
struct DrumLayers {
  // The first hit occupies the ordinary note slot. The others coincide.
  Clip extra[maxHits - 1][Rows]{};
  byte legacy[4]{}; // v2 stored its four track defaults here.
};
struct Song {
  Clip clip[N][Rows]{};
  Strip strip[N]{};
  Matrix midi, audio;
  byte master = 83, tempo = 112, kit = 0;
  byte slot[N]{}, stopped[N]{};
  DrumLayers drums{};
  Clip &part(int t, int s, int lane) {
    return t || !lane ? clip[t][s] : drums.extra[lane - 1][s];
  }
  const Clip &part(int t, int s, int lane) const {
    return t || !lane ? clip[t][s] : drums.extra[lane - 1][s];
  }
  Hits hits(int t, int s, int k) const {
    Hits out;
    for (int j = 0; j < (t ? 1 : maxHits); ++j) {
      auto a = part(t, s, j).steps[k];
      if (a.vel)
        out.notes[out.count++] = a;
    }
    return out;
  }
  void setHits(int s, int k, const Hits &hits) {
    for (int j = 0; j < maxHits; j++)
      part(0, s, j).steps[k] = hits.notes[j];
  }
};
struct Snapshot {
  byte magic[4] = {'A', 'P', 'C', 3};
  char name[13]{};
  Song song{};
  uint32_t hash = 0;
  static constexpr size_t oldPayload() {
    return offsetof(Snapshot, song) + offsetof(Song, drums);
  }
  uint32_t digest(size_t bytes = offsetof(Snapshot, hash)) const {
    uint32_t x = 2166136261u;
    auto p = reinterpret_cast<const byte *>(this);
    for (unsigned i = 0; i < bytes; i++)
      x = (x ^ p[i]) * 16777619u;
    return x;
  }
  bool restore() {
    if (!memcmp(magic, "APC\1", 4)) {
      // v1 had a single Kit lane with literal notes. Keep those notes fixed.
      uint32_t stored;
      memcpy(&stored, reinterpret_cast<const byte *>(this) + oldPayload(), 4);
      if (stored != digest(oldPayload()))
        return false;
      song.drums = {};
      magic[3] = 3;
      hash = digest();
    } else if (!memcmp(magic, "APC\2", 4)) {
      if (hash != digest())
        return false;
      // Freeze every former reference to a track default as a literal hit.
      for (int s = 0; s < Rows; ++s)
        for (int k = 0; k < Length; ++k) {
          Hits fixed;
          for (int j = 0; j < maxHits; ++j) {
            auto a = song.part(0, s, j).steps[k];
            if (a.key == 128)
              a.key = song.drums.legacy[j];
            if (a.vel)
              fixed.put(a, false);
          }
          song.setHits(s, k, fixed);
        }
      memset(song.drums.legacy, 0, sizeof song.drums.legacy);
      magic[3] = 3;
      hash = digest();
    }
    return valid();
  }
  bool valid() const {
    if (memcmp(magic, "APC\3", 4) || name[12] || !name[0] || hash != digest())
      return false;
    for (char c : name)
      if (c && c != ' ' && !(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9'))
        return false;
    if (song.tempo < 50 || song.tempo > 200 || song.kit > 7 ||
        song.master > 127)
      return false;
    for (int t = 0; t < N; t++) {
      const auto &s = song.strip[t];
      if (s.volume > 127 || s.pan > 127 || s.x > 127 || s.y > 127 ||
          s.program >= 8 || s.tone > 127 || s.attack > 127 || s.release > 127 ||
          song.slot[t] >= Rows)
        return false;
      for (int d = 0; d < (t ? 1 : maxHits); d++) {
        for (int s = 0; s < Rows; s++)
          for (auto e : song.part(t, s, d).steps)
            if (e.key > 127 || e.vel > 127)
              return false;
      }
      for (auto *m : {&song.audio, &song.midi})
        if (m->source[t] > 4 || m->sink[t] > 4)
          return false;
    }
    for (int r = 0; r < Rows; r++)
      for (auto *m : {&song.audio, &song.midi})
        if (m->wet[r] & m->dry[r])
          return false;
    return true;
  }
};
inline void midiFX(void *, pb::Block &b, unsigned, pb::Parameter type) {
  const int count = b.count;
  for (int i = 0; i < count; i++) {
    auto &e = b.events[i];
    if (!e.attack() && !e.release())
      continue;
    if (type == 4 && e.attack())
      e.b = std::max(1, e.b / 2);
    if (type == 2)
      e.a = limit(e.a + 12);
    if (type == 1 || type == 3) {
      auto x = e;
      if (e.a <= 120) {
        x.a = e.a + 7;
        b.push(x);
      }
      if (type == 1 && e.a <= 123) {
        x.a = e.a + 4;
        b.push(x);
      }
    }
  }
}
struct Voice {
  uint32_t phase = 0, inc = 0;
  int level = 0, goal = 0, filter = 0;
  byte key = 0, src = 0, tr = 0;
  bool held = false, down = false;
  unsigned strike = 0;
  uint32_t previewFrames = 0;
};
struct Filter {
  int z = 0;
  int process(int kind, int v, uint32_t frame) {
    switch (kind) {
    case 1:
      return z += (v - z) >> 4;
    case 2:
      return std::clamp(v * 4, -5400, 5400);
    case 3:
      return (frame & 4096) ? v : v / 4;
    case 4:
      return v / 512 * 512;
    }
    return v;
  }
};
struct Music {
  Song song{};
  DrumRoles roles = factoryRoles;
  bool configure(const DrumRoles &next) {
    if (seq.transport().playing || recording)
      return false;
    roles = next;
    return true;
  }
  pb::Engine patch;
  static constexpr int direct = 12;
#ifdef APC_R105
  // Separate note ownership for Delta, including unison with live Bell.
  static constexpr int delta = direct + N, sources = delta + 1;
  unsigned scene = 0;
#else
  static constexpr int sources = direct + N;
#endif
  pb::Id from[sources]{}, to[N]{};
  mini::Sequencer seq;
  mini::Id ids[N][Rows][Length]{};
  struct Input {
    pb::Id port;
    pb::Event event;
  };
  Input queue[64]{};
  int queued = 0;
  uint32_t frames = 0, drops = 0, fullSteps = 0;
  bool pedal[sources]{};
  Voice voice[16]{};
#ifdef APC_R135
  r135::Sound library;
#endif
#ifdef APC_LIVE_SAMPLES
  r99::Player attacks;
  bool richReed = true;
  uint32_t attackSession[sources + 1]{};
  // Call with the retired origin before accepting a new session. The host
  // must also retire its queued packets, including stale Note Off and CC64.
  void detachLayer(unsigned src, uint32_t session) {
    if (src > sources || attackSession[src] != session) return;
    attacks.detach({byte(src), session});
#ifdef APC_R135
    library.detach(src);
#endif
    for (auto &v : voice)
      if (v.src == src) v = {};
    if (src < sources) pedal[src] = false;
    ++attackSession[src];
  }
#endif
  apc::map::Drums drums[8]{};
  byte soundingDrums = 0;
  int16_t delay[2][4096]{};
  Filter inFilter[8]{}, outFilter[5][2]{};
  int monitor = 0;
  int peak[5]{};
  byte armed = 0;
  bool recording = false;
  bool panic = false;
  static void sequenced(void *context, const mini::Output &o) {
    auto &m = *static_cast<Music *>(context);
    if (o.port != mini::Port::Playback)
      return;
    byte at = byte(o.frame - m.begin);
    if (o.track) {
      m.patch.send(m.from[4 + o.track],
                   {at, o.midi.status, o.midi.a, o.midi.b});
      return;
    }
    // One timing event per occupied Kit step keeps a fully populated set
    // within the stock Sequencer's event limit. Expand into one-shot notes
    // before patch processing. Every hit has its own pitch and velocity.
    if (!o.midi.on() || o.midi.source >= Rows || o.midi.a >= Length)
      return;
    for (int d = 0; d < maxHits; d++) {
      auto a = m.song.part(0, o.midi.source, d).steps[o.midi.a];
      if (a.vel)
        m.patch.send(m.from[4], {at, 144, a.key, a.vel});
    }
  }
  mini::Frame begin = 0;
  void init() {
    seq.attach({this, sequenced});
    int src = patch.node(), dest = patch.node();
    for (auto &i : from)
      i = patch.port(src, pb::Side::source, pb::Kind::midi, "Player");
    for (auto &i : to)
      i = patch.port(dest, pb::Side::sink, pb::Kind::midi, "Part");
    song.midi.wet[0] = 4;
    song.midi.wet[1] = 8;
    song.midi.wet[2] = 255;
    song.midi.wet[3] = 16;
    song.midi.wet[4] = 1;
    song.audio.wet[0] = 255;
    song.audio.wet[3] = 4;
    song.audio.wet[4] = 8;
    constexpr byte scale[] = {0, 3, 7, 10, 12, 15, 19, 22};
    for (int t = 0; t < 8; t++) {
      auto &v = song.strip[t];
      v.program = t;
      v.volume = t == 0 ? 95 : t == 1 ? 90 : 72;
      v.pan = t == 3 ? 43 : t == 4 ? 89 : 64;
      v.release = t == 3 ? 94 : 38;
      for (int s = 0; s < 4; s++)
        for (int k = 0; k < 32; k++) {
          if (t > 4 || (s == 0 && t == 4))
            continue;
          int i = k % 16;
          int root = 38 + (k >= 16 ? 5 : 0) + (s == 1 ? 3 : s == 2 ? 7 : 0);
          Step &a = song.clip[t][s].steps[k];
          if (!t) {
            if (i % 4 == 0)
              a = {byte(kitRoot + (i % 8 ? 1 : 0)), 115};
            else if ((i % 2 == 0 && s != 3) || (s == 2 && i == 15))
              a = {byte(kitRoot + (i == 6 ? 3 : 2)), byte(i == 6 ? 85 : 55)};
            // Let the player see and hear simultaneous drum colours on entry.
            if (s == 0 && k % 16 == 0)
              song.part(0, s, 1).steps[k] = {kitRoot + 2, 55};
          } else if (t == 1 &&
                     (i == 0 || i == 3 || i == 7 || i == 10 || i == 12))
            a = {byte(root + (i == 10 ? 7 : 0)), 102};
          else if (t == 2 &&
                   (i == 0 || i == 2 || i == 5 || i == 8 || i == 11 || i == 14))
            a = {byte(root + 24 + scale[(i * 3 + s) % 5]), 85};
          else if (t == 3 && i % 8 == 0)
            a = {byte(root + 12 + (i ? 7 : 0)), 79};
          else if (t == 4 && i % 4 == 2)
            a = {byte(root + 24 + scale[(i / 4 + 2 * s) % 7]), 61};
        }
    }
    rebuild();
  }
  void quiet() {
#ifdef APC_R135
    library.silence();
#endif
#ifdef APC_LIVE_SAMPLES
    attacks.panic();
#endif
    for (auto &v : voice)
      v = {};
    for (auto &d : drums)
      d = {};
    soundingDrums = 0;
    for (auto &x : inFilter)
      x = {};
    for (auto &pair : outFilter)
      for (auto &x : pair)
        x = {};
    memset(delay, 0, sizeof delay);
    memset(pedal, 0, sizeof pedal);
    queued = 0;
  }
  static int source(int r, int t) { return r == 2 ? 4 + t : r < 2 ? r : r - 1; }
  void wire() {
    // Retire the old voices before moving a cable or changing its note mapping.
    quiet();
    auto &w = patch.edit();
    w.count = 0;
    auto insert = [&](int p, int kind) {
      auto &ch = w.chains[p];
      ch.count = 0;
      if (kind)
        ch.add({pb::Kind::midi, midiFX, nullptr, pb::Parameter(kind)});
    };
    auto &m = song.midi;
    for (int t = 0; t < N; t++) {
      // Private editor inputs reach the selected instrument even if its
      // Keyboard and Seq cables are disconnected. No saved cable is edited.
      w.set({from[direct + t], to[t], false}, true);
      insert(to[t], m.sink[t]);
      for (int r = 0; r < Rows; r++) {
        int p = from[source(r, t)];
        insert(p, m.source[r]);
        if (m.connected(r, t))
          w.set({byte(p), to[t], m.original(r, t)}, true);
      }
    }
#ifdef APC_R105
    w.set({from[delta], to[5], false}, true);
#endif
    if (patch.submit() != pb::Error::ok)
      ++drops;
  }
  static constexpr mini::Tick gate(int t) {
    return mini::step * (t == 3 ? 740 : 83) / 100;
  }
  void sync(int t, int s, int i) {
    auto &id = ids[t][s][i];
    auto a = song.clip[t][s].steps[i];
    if (!t) {
      a = {byte(i), byte(song.hits(0, s, i).count ? 96 : 0)};
      if (id && a.vel)
        return;
    }
    if (a.vel) {
      mini::Event note{i * mini::step, gate(t),
                       mini::Midi::note(a.key, a.vel, t, s)};
      auto result = id ? seq.update(id, note) : seq.add({t, s}, note);
      if (result) {
        if (!id)
          id = result.id;
      } else
        ++drops;
    } else if (id) {
      seq.erase(id);
      id = 0;
    }
  }
  void launch(int t, int s, bool immediate = false) {
#ifdef APC_R105
    ++scene;
#endif
    seq.request({s < 0 ? mini::Op::StopTrack : mini::Op::Launch,
                 {t, std::max(0, s)},
                 (!immediate && seq.transport().playing) ? mini::When::NextBar
                                                         : mini::When::Now});
  }
  void rebuild() {
    seq.reset();
    memset(ids, 0, sizeof ids);
    recording = false;
    armed = 0;
    seq.tempo(1000 * song.tempo);
    for (int t = 0; t < N; t++) {
      for (int s = 0; s < Rows; s++) {
        seq.pattern({t, s}, {mini::bar * 2});
        for (int i = 0; i < Length; i++)
          sync(t, s, i);
      }
      launch(t, song.slot[t]);
      if (song.stopped[t])
        launch(t, -1);
    }
    wire();
  }
  bool enqueue(int src, pb::Event e) {
    if (queued == 64) {
      ++drops;
      quiet();
      return false;
    }
    queue[queued++] = {from[src], e};
    return true;
  }
  // Step previews use the Seq cable including its dry tap and inserts when
  // present. The private direct input is also available on unrouted parts.
  void preview(int t, Step a) {
    int src = song.midi.connected(2, t) ? source(2, t) : direct + t;
    if (!panic && a.vel)
      enqueue(src, {0, byte(144 | t), a.key, a.vel, 1});
  }
  void capture(int t, int n, int v) {
    if (!recording || !(armed & (1 << t)))
      return;
    auto h = seq.head(t);
    int slot = song.slot[t],
        k = ((h.position + mini::step / 2) / mini::step) % Length;
    Step hit{byte(n), byte(v)};
    if (t)
      song.clip[t][slot].steps[k] = hit;
    else {
      auto hits = song.hits(t, slot, k);
      if (!hits.put(hit, false)) {
        ++fullSteps;
        return;
      }
      song.setHits(slot, k, hits);
    }
    sync(t, slot, k);
  }
  void focusedKey(int t, int n, int v, int row) {
    // Audition the selected tap without sending to that source's other
    // destinations. The patch still applies the destination insert once.
    pb::Block b;
    b.push({0, byte((v ? 144 : 128) | t), byte(n), byte(v)});
    auto &a = song.midi;
    if (a.connected(row, t) && !a.original(row, t) && a.source[row])
      midiFX(nullptr, b, 0, a.source[row]);
    for (int i = 0; i < b.count; i++)
      enqueue(direct + t, b.events[i]);
  }
  void input(int r, int s, int n, int v) {
    if (!enqueue(source(r, 0), {0, byte(s), byte(n), byte(v)}))
      return;
    if (r == 0 && s == 176 && n == 64)
      for (int t = 0; t < N; t++)
        enqueue(direct + t, {0, 176, 64, byte(v)});
    if (recording && s == 144 && v)
      for (int t = 0; t < N; t++)
        if (song.midi.connected(r, t))
          capture(t, n, v);
  }
#ifdef APC_R105
  __attribute__((noinline))
#endif
  void note(int t, pb::Event e) {
    int src = 0;
    while (src < sources && from[src] != e.origin)
      src++;
    if (src == sources)
      return;
    // Keep playback, timed previews, and held editor keys independent even
    // when they have the same pitch and use the same MIDI inserts.
    if (e.cable == 1 && e.attack())
      src = sources;
    if ((e.status & 240) == 192) {
      if (t)
        song.strip[t].program = e.a % 8;
      else
        song.kit = e.a % 8;
      return;
    }
    if ((e.status & 240) == 176 && e.a != 64) {
      auto &s = song.strip[t];
      switch (e.a) {
      case 7:
        s.volume = e.b;
        break;
      case 10:
        s.pan = e.b;
        break;
      case 73:
        s.attack = e.b;
        break;
      case 72:
        s.release = e.b;
        break;
      case 74:
        s.tone = e.b;
        break;
      case 91:
        s.x = e.b;
        break;
      case 93:
        s.y = e.b;
        break;
      }
      return;
    }
    if ((e.status & 240) == 176 && e.a == 64) {
      pedal[src] = e.b >= 64;
#ifdef APC_R135
      if (t == 2 && !pedal[src]) library.off(src, -1, false);
#endif
      if (!pedal[src])
        for (auto &v : voice)
          if (v.src == src && v.tr == t && !v.down) {
            v.held = false;
#ifdef APC_LIVE_SAMPLES
            attacks.release(byte(&v - voice));
#endif
          }
      return;
    }
    if (e.release()) {
#ifdef APC_R135
      if (t == 2) library.off(src, e.a, pedal[src]);
#endif
      for (auto &v : voice)
        if (v.tr == t && v.key == e.a && v.src == src) {
          v.down = false;
          v.held = pedal[src];
#ifdef APC_LIVE_SAMPLES
          if (!v.held) attacks.release(byte(&v - voice));
#endif
        }
    } else if (e.attack()) {
#ifdef APC_R135
      if (t == 2 && (src == direct + 2 || src == 0) &&
          library.attack(src, e.a, e.b))
        return;
#endif
      if (!t) {
        unsigned index = drumIndex(e.a);
        auto sound = drumSound(song.kit, e.a);
#ifdef APC_LIVE_SAMPLES
        if (attacks.strike({byte(src), attackSession[src]}, 0, sound % 8,
                           e.a, e.b, sound / 8))
          return; // sample replaces the hit, never double it
#endif
        soundingDrums |= 1 << (index / 8);
        drums[index / 8].hit(sound / 8, sound % 8, e.b);
        return;
      }
      Voice *pick = &voice[0];
      for (auto &v : voice) {
        if (v.tr == t && v.src == src && v.key == e.a) {
          pick = &v;
          break;
        }
        if (v.level < pick->level || (!v.down && pick->down))
          pick = &v;
      }
#ifdef APC_LIVE_SAMPLES
      const byte slot = byte(pick - voice);
      attacks.cancel(slot); // even a synth-only voice can steal a sampled one
      if (t == 2 || t == 5)
        attacks.strike({byte(src), attackSession[src]}, t,
                       t == 2 ? mmb1::reed : mmb1::halo, e.a, e.b, 0, slot);
#endif
      constexpr uint32_t freq[] = {731558,  775059,  821146,  869973,
                                   921705,  976513,  1034588, 1096102,
                                   1161274, 1230329, 1303487, 1381005};
      *pick = {0,         freq[e.a % 12] << (e.a / 12),
               0,         int(e.b) * 100,
               0,         e.a,
               byte(src), byte(t),
               true,      true,
               240};
      if (src == sources)
        pick->previewFrames = uint32_t((gate(t) + song.tempo - 1) / song.tempo);
    }
  }
  static int pcm(int n) { return std::clamp(n, -32767, 32767); }
#ifdef APC_R105
  __attribute__((noinline))
#endif
  void render(int16_t *out, int count) {
#ifdef APC_R135
    library.latch(panic);
#endif
    begin = seq.transport().frame;
    patch.begin(count);
    for (int i = 0; i < queued; i++) {
      auto e = queue[i];
      if (patch.send(e.port, e.event) != pb::Error::ok) {
        ++drops;
        quiet();
        break;
      }
    }
    queued = 0;
    auto before = patch.stats().dropped;
    seq.advance(count);
    patch.run();
    if (patch.stats().dropped != before) {
      ++drops;
      quiet();
      std::fill_n(out, count * 2, 0);
      return;
    }
    int j[N]{};
    bool solo = false;
    for (auto &s : song.strip)
      solo |= s.solo;
#ifdef APC_R105
    // Each patch block is ordered by offset. Visit the inputs only when a
    // message is due, keeping the existing track and event tie breaks.
    int nextMidi = 0;
    unsigned active = 0;
    unsigned routes[N]{};
    for (int t = 0; t < N; ++t) {
      auto &s = song.strip[t];
      if (s.mute || (solo && !s.solo)) continue;
      for (int r = 0; r < Rows; ++r)
        if (song.audio.connected(r, t)) routes[t] |= 1u << r;
    }
#endif
    for (int f = 0; f < count; f++, frames++) {
      int dry[8]{};
#ifdef APC_R105
      if (f == nextMidi) {
        nextMidi = count;
        for (int t = 0; t < N; ++t) {
          auto &b = patch.block(to[t]);
          while (j[t] < b.count && b.events[j[t]].offset <= f)
            note(t, b.events[j[t]++]);
          if (j[t] < b.count) nextMidi = std::min(nextMidi, int(b.events[j[t]].offset));
        }
        active = 0;
        for (int i = 0; i < 16; ++i)
          if (voice[i].level || voice[i].held || voice[i].strike) active |= 1u << i;
      }
      for (unsigned left = active; left; left &= left - 1) {
        auto &v = voice[__builtin_ctz(left)];
#else
      for (int t = 0; t < N; t++) {
        auto &b = patch.block(to[t]);
        while (j[t] < b.count && b.events[j[t]].offset <= f)
          note(t, b.events[j[t]++]);
      }
      for (auto &v : voice) {
#endif
        if (!v.level && !v.held && !v.strike)
          continue;
        auto &s = song.strip[v.tr];
        if (v.held || v.strike)
          v.level = std::min(v.goal, v.level + 1 + 260 / (1 + s.attack));
        else
          v.level =
              std::max(0, v.level - 1 - (v.level >> (6 + s.release / 24)));
        if (v.strike)
          --v.strike;
        if (v.previewFrames && !--v.previewFrames) {
          v.held = v.down = false;
#ifdef APC_LIVE_SAMPLES
          attacks.release(byte(&v - voice));
#endif
        }
        v.phase += v.inc;
        int ramp = (v.phase >> 24) - 128, tri = 2 * std::abs(ramp) - 128;
        int overtone = std::abs(int((v.phase * 3) >> 23) - 256) - 128;
        int wave = tri;
        switch (s.program) {
        case 0:
          wave = ramp > 0 ? 96 : -96;
          break;
        case 1:
          wave = tri + (ramp >> 2);
          break;
        case 2:
#ifdef APC_LIVE_SAMPLES
          wave = richReed && v.tr == 2 ? r99::reed(v.phase, v.goal / 100, s.tone)
                                       : (tri * 2 + overtone) / 3;
#else
          wave = (tri * 2 + overtone) / 3;
#endif
          break;
        case 3:
          wave = (ramp + tri) / 2;
          break;
        case 4:
          wave = ramp;
          break;
        case 5:
          wave = (tri + overtone) / 2;
          break;
        case 6:
          wave = ramp > 64 ? 115 : -38;
          break;
        case 7:
          wave = (tri + (std::abs(int((v.phase * 2) >> 23) - 256) - 128)) / 2;
          break;
        }
        v.filter += (wave - v.filter) * (4 + s.tone) / 160;
        dry[v.tr] += v.filter * v.level / 384;
      }
      for (int group = 0; group < 8; ++group)
        if (soundingDrums & (1 << group))
          dry[0] += drums[group].sample() / 2;
#ifdef APC_LIVE_SAMPLES
      attacks.mix<2>(dry);
#ifdef APC_R135
      if (library.mask) dry[2] += library.mix();
#endif
#endif
      int bus[5][2]{};
      auto &a = song.audio;
      for (int t = 0; t < 8; t++) {
        auto &s = song.strip[t];
        if (s.mute || (solo && !s.solo))
          continue;
#ifdef APC_R105
        // Stateful filters keep running into silence. All other inserts give
        // zero on zero input and have no state to advance.
        if (!dry[t] && a.source[t] != 1) continue;
#endif
        int x = dry[t] * s.volume / 112;
        int wet = inFilter[t].process(a.source[t], x, frames);
#ifdef APC_R105
        for (unsigned left = routes[t]; left; left &= left - 1) {
            int r = __builtin_ctz(left);
#else
        for (int r = 0; r < 5; r++)
          if (a.connected(r, t)) {
#endif
            int y = a.original(r, t) ? x : wet;
            if (r >= 3)
              y = y * (r == 3 ? s.x : s.y) / 127;
            bus[r][0] += y * (127 - s.pan) / 96;
            bus[r][1] += y * s.pan / 96;
          }
      }
      for (int r = 4; r >= 0; r--) {
        auto &p = bus[r];
#ifdef APC_R105
        if (a.sink[r])
#endif
        for (int ch = 0; ch < 2; ch++)
          p[ch] = outFilter[r][ch].process(a.sink[r], p[ch], frames);
        peak[r] = std::max(peak[r], std::max(std::abs(p[0]), std::abs(p[1])));
        if (r >= 3) {
          int k = r - 3;
          auto &tap = delay[k][frames & (k ? 4095 : 2047)];
          int ret = tap;
          tap = pcm((p[0] + p[1]) / 2 + ret * (k ? 5 : 3) / 8);
          bus[0][k] += ret / 2;
          bus[0][1 - k] += ret / 4;
        }
      }
      for (int ch = 0; ch < 2; ch++) {
        int y = bus[monitor][ch] * int(song.master) / 48;
        // Keep headroom for simultaneous hits and accumulated return tails.
        if (std::abs(y) > 21000) {
          int over = std::abs(y) - 21000;
          y = (y < 0 ? -1 : 1) * (21000 + int(11000ll * over / (over + 11000)));
        }
        *out++ = panic ? 0 : pcm(y);
      }
    }
    // Retire silent banks once per block so the RP2040 need not run the
    // noise and oscillator loops for all 64 possible hits every sample.
    for (int g = 0; g < 8; ++g)
      if (soundingDrums & (1 << g)) {
        bool active = false;
        for (auto &v : drums[g].voices)
          active |= v.level > 0;
        if (!active)
          soundingDrums &= ~(1 << g);
      }
    for (int t = 0; t < 8; t++) {
      auto h = seq.head(t);
      if (h.slot >= 0 && h.slot < Rows)
        song.slot[t] = h.slot;
      song.stopped[t] = !h.enabled;
    }
  }
};
} // namespace live
