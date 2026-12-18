#pragma once
#include "mini/sequencer.hpp"
#include <type_traits>

// SQP1 is a musical project, not a memory image. The enclosing Studio project
// supplies the CRC. All integers on the wire are unsigned little endian.
namespace studio {
namespace score_io {
using namespace mini;
using Write = bool (*)(const void *, unsigned);
using Read = bool (*)(void *, unsigned);
constexpr uint32_t magic = 0x31505153; // SQP1
constexpr unsigned headerBytes = 29, trackBytes = 14 + maxChain, patternBytes = 27, passBytes = 10,
                   rowBytes = 21;
constexpr unsigned fixedBytes =
    headerBytes + slots * tracks + tracks * trackBytes + tracks * slots * patternBytes;
constexpr unsigned maxBytes = fixedBytes + maxPasses * passBytes + maxRows * rowBytes;
static_assert(tracks == 8 && slots * tracks <= 256 && maxChain == 8 && maxPasses < 256 &&
              maxRows <= 65535 && maxLength <= UINT32_MAX);

// v1 has no public operation to assign existing IDs and take ownership to
// restored rows. Its first member is detail::State. C++ standard-layout objects
// and their first members are pointer-interconvertible. Keep this one adapter
// specific to the Ensemble v1 snapshot. No padding or pointers go on the wire.
static_assert(apiVersion == 1 && std::is_standard_layout_v<Sequencer>);
inline const detail::State &state(const Sequencer &s) {
  return *reinterpret_cast<const detail::State *>(&s);
}
inline detail::State &state(Sequencer &s) {
  return *reinterpret_cast<detail::State *>(&s);
}

// Each callback transfers one small record. No file-sized buffer or second player.
struct Packet {
  uint8_t bytes[headerBytes];
  unsigned pos = 0;
  void u8(unsigned x) { bytes[pos++] = uint8_t(x); }
  void u16(unsigned x) {
    u8(x);
    u8(x >> 8);
  }
  void u32(uint32_t x) {
    u16(x);
    u16(x >> 16);
  }
  unsigned u8() { return bytes[pos++]; }
  unsigned u16() {
    const auto lo = u8();
    return lo | (u8() << 8);
  }
  uint32_t u32() {
    const auto lo = u16();
    return lo | (uint32_t(u16()) << 16);
  }
  bool send(Write writer, unsigned n) {
    if (pos != n) return false;
    pos = 0;
    return writer(bytes, n);
  }
  bool receive(Read reader, unsigned n) {
    pos = 0;
    return reader(bytes, n);
  }
};
static_assert(trackBytes <= headerBytes && patternBytes <= headerBytes && rowBytes <= headerBytes &&
              passBytes <= headerBytes && tracks <= int(headerBytes));

inline bool save(const Sequencer &s, Write write) {
  const auto &d = state(s);
  if (!write || d.freeTake) return false;
  Packet w;
  w.u32(magic);
  w.u8(tracks);
  w.u8(slots);
  w.u16(d.used);
  w.u8(d.passCount);
  w.u32(d.seed);
  w.u32(d.serial);
  w.u32(d.rate);
  w.u32(d.arp.interval);
  w.u16(d.arp.gate);
  w.u8(d.arp.octaves);
  w.u8(unsigned(d.arp.order) | (d.arp.latch ? 128u : 0u));
  if (!w.send(write, headerBytes)) return false;
  for (const auto &scene : d.scenes) {
    for (int slot : scene.slots)
      w.u8(slot + 2);
    if (!w.send(write, tracks)) return false;
  }
  for (const auto &t : d.track) {
    const auto &m = t.mix;
    w.u8(t.slot);
    w.u8(t.count);
    w.u8(t.index);
    w.u8(t.enabled | (m.mute << 1) | (m.solo << 2));
    for (int j = 0; j < maxChain; ++j)
      w.u8(j < t.count ? t.chain[j] : 0);
    w.u8(m.transpose + 127);
    w.u8(m.velocity);
    w.u8(m.swing);
    w.u8(m.speed + 1);
    w.u8(unsigned(m.direction));
    w.u8(m.echoes);
    w.u32(m.delay);
    if (!w.send(write, trackBytes)) return false;
  }
  for (const auto &bank : d.patterns)
    for (const auto &p : bank) {
      w.u32(p.length);
      w.u32(p.freeFrames);
      w.u8(p.loop | (p.curve.enabled << 1) | (p.curve.linear << 2));
      w.u8(p.curve.cc);
      w.u8(p.curve.channel);
      for (auto v : p.curve.values)
        w.u8(v);
      if (!w.send(write, patternBytes)) return false;
    }
  for (int i = 0; i < d.passCount; ++i) {
    const auto &p = d.passes[i];
    w.u32(p.id);
    w.u32(p.group);
    w.u8(p.target.track * slots + p.target.slot);
    w.u8(p.muted);
    if (!w.send(write, passBytes)) return false;
  }
  for (int i = 0; i < d.used; ++i) {
    const auto &a = d.items[i];
    w.u32(a.id);
    w.u32(a.at);
    w.u32(a.gate);
    w.u8(a.track * slots + a.slot);
    w.u8(a.passIndex);
    w.u8(a.chance);
    w.u8(a.repeats);
    w.u8(a.every);
    w.u8(a.midi.status);
    w.u8(a.midi.a);
    w.u8(a.midi.b);
    w.u8(a.midi.source);
    if (!w.send(write, rowBytes)) return false;
  }
  return true;
}

inline bool load(Sequencer &s, Read read) {
  Packet r;
  if (!r.receive(read, headerBytes) || r.u32() != magic || r.u8() != tracks || r.u8() != slots)
    return false;
  const unsigned rows = r.u16(), passes = r.u8();
  if (rows > maxRows || passes > maxPasses) return false;
  s.reset(r.u32());
  auto &d = state(s);
  const Id serial = r.u32();
  const auto bpm = r.u32();
  if (bpm > 300000 || !s.tempo(int(bpm))) return false;
  Arp arp;
  arp.interval = r.u32();
  arp.gate = r.u16();
  arp.octaves = r.u8();
  const auto order = r.u8();
  arp.order = Order(order & 127);
  arp.latch = order & 128;
  if (!s.arp(arp)) return false;
  for (int slot = 0; slot < slots; ++slot) {
    if (!r.receive(read, tracks)) return false;
    Scene scene;
    for (int &part : scene.slots)
      part = int(r.u8()) - 2;
    if (!s.scene(slot, scene)) return false;
  }
  for (int tr = 0; tr < tracks; ++tr) {
    if (!r.receive(read, trackBytes)) return false;
    auto &t = d.track[tr];
    t.slot = r.u8();
    t.count = r.u8();
    t.index = r.u8();
    const auto flags = r.u8();
    if (flags > 7 || t.slot >= slots || t.count > maxChain ||
        (t.count ? t.index >= t.count : t.index != 0))
      return false;
    for (int &part : t.chain) {
      part = r.u8();
      if (part >= slots) return false;
    }
    if (t.count && t.slot != t.chain[t.index]) return false;
    t.enabled = flags & 1;
    Mix m;
    m.mute = flags & 2;
    m.solo = flags & 4;
    m.transpose = int(r.u8()) - 127;
    m.velocity = r.u8();
    m.swing = r.u8();
    m.speed = int(r.u8()) - 1;
    m.direction = Direction(r.u8());
    m.echoes = r.u8();
    m.delay = r.u32();
    if (!s.mix(tr, m)) return false;
  }
  for (int tr = 0; tr < tracks; ++tr)
    for (int slot = 0; slot < slots; ++slot) {
      if (!r.receive(read, patternBytes)) return false;
      Pattern p;
      p.length = r.u32();
      p.freeFrames = r.u32();
      const auto flags = r.u8();
      if (flags > 7) return false;
      p.loop = flags & 1;
      p.curve.enabled = flags & 2;
      p.curve.linear = flags & 4;
      p.curve.cc = r.u8();
      p.curve.channel = r.u8();
      for (auto &v : p.curve.values)
        v = r.u8();
      if (!s.pattern({tr, slot}, p)) return false;
    }
  for (unsigned i = 0; i < passes; ++i) {
    if (!r.receive(read, passBytes)) return false;
    auto &p = d.passes[i];
    p.id = r.u32();
    p.group = r.u32();
    const int dest = r.u8();
    const auto mute = r.u8();
    if (dest >= slots * tracks || mute > 1 || !p.group || p.group >= p.id || p.id > serial ||
        (i && p.id <= d.passes[i - 1].id))
      return false;
    p.target = {dest / slots, dest % slots};
    p.muted = mute;
    for (unsigned j = 0; j < i; ++j) {
      const auto &q = d.passes[j];
      if (q.id == p.group ||
          (q.group == p.group && (q.target.track != p.target.track || q.target.slot != p.target.slot)))
        return false;
    }
  }
  d.passCount = passes;
  Id last = 0;
  for (unsigned i = 0; i < rows; ++i) {
    if (!r.receive(read, rowBytes)) return false;
    const auto id = r.u32();
    Event e;
    e.at = r.u32();
    e.gate = r.u32();
    const int dest = r.u8();
    const auto pass = r.u8();
    if (dest >= slots * tracks || pass > passes || id <= last || id > serial) return false;
    const Target target{dest / slots, dest % slots};
    for (unsigned j = 0; j < passes; ++j) {
      const auto &p = d.passes[j];
      if (id == p.id || id == p.group) return false;
      if (pass == j + 1 &&
          (id <= p.id || p.target.track != target.track || p.target.slot != target.slot))
        return false;
    }
    e.chance = r.u8();
    e.repeats = r.u8();
    e.every = r.u8();
    e.midi = {uint8_t(r.u8()), uint8_t(r.u8()), uint8_t(r.u8()), uint8_t(r.u8())};
    // Public insert validates musical limits and reconstructs the slot index.
    if (!s.add(target, e)) return false;
    d.items[i].id = last = id; // probabilistic steps use the original row ID
    d.items[i].passIndex = pass;
  }
  d.serial = serial;
  return true;
}
} // namespace score_io

inline bool saveScore(const mini::Sequencer &s, bool (*write)(const void *, unsigned)) {
  return score_io::save(s, write);
}
inline bool loadScore(mini::Sequencer &s, bool (*readBytes)(void *, unsigned)) {
  if (!readBytes) return false;
  if (score_io::load(s, readBytes)) return true;
  s.reset(); // the shell already stopped all sound. Never expose a partial project.
  return false;
}
} // namespace studio
