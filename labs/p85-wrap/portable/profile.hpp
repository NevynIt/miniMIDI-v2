#pragma once
#include <cstdint>
#include <cstddef>

namespace p85 {
using Frame = uint64_t;
using Byte = uint8_t;
using Device = uint64_t;

// Upper word is USB VID:PID; lower word is an optional stable unit key.
// With no USB ID use a nonzero named-profile key in the low word.
constexpr Device usb(uint16_t vendor, uint16_t product, uint32_t unit = 0) {
  return Device(vendor) << 48 | Device(product) << 32 | unit;
}
constexpr Byte beatsPerBar[] = {7, 4, 6, 3, 2};
constexpr Byte unitSteps[] = {2, 4, 2, 4, 4};
constexpr Byte tempos[] = {60, 80, 100, 120, 200};
constexpr Byte maxHits = 64;
struct Part {
  Byte program = 1, output = 0, channel = 0;
  uint16_t bank = 0;
  int8_t transpose = 0, scale = -1;
  Byte arp = 0, slot = 0;
};
struct Scene {
  Byte split = 60;
  Part parts[2] = {{1, 0, 0}, {2, 0, 1}};
};
struct Pulse {
  Byte tempo = 120, count = 1, meters[5] = {1}, accents[5] = {9, 1, 9, 1, 1};
  Byte length() const { return beatsPerBar[meters[0]] * unitSteps[meters[0]]; }
};
struct Hit {
  int16_t key; // Signed interval for arps, GM number for drums.
  Byte step, velocity;
};
struct Pattern {
  Byte count = 0;
  Hit hits[maxHits]{};
  bool put(int key, int step, Byte velocity) {
    for (unsigned i = 0; i < count; ++i) {
      auto &x = hits[i];
      if (x.key == key && x.step == step) {
        x.velocity = velocity;
        return true;
      }
    }
    if (count == maxHits)
      return false;
    hits[count++] = {int16_t(key), Byte(step), velocity};
    return true;
  }
};
struct Profile {
  Device device = 0;
  Byte first = 21, count = 88, pedals = 2, sustain = 64, modifier = 67, middle = 66;
  Byte recordPedal = 0, lights = 0, enabled = 1, drumBase = 36;
  Scene scene{};
  uint32_t saved = 0;
  Scene presets[24]{};
  Pulse pulse{}, stored{};
  Byte hasStored = 0;
  Pattern arps[2][4]{};
  Pattern loops[5] = {{4, {{36, 0, 90}, {38, 4, 90}, {36, 8, 90}, {38, 12, 90}}},
                      {8,
                       {{42, 0, 90},
                        {42, 2, 90},
                        {42, 4, 90},
                        {42, 6, 90},
                        {42, 8, 90},
                        {42, 10, 90},
                        {42, 12, 90},
                        {46, 14, 90}}},
                      {5, {{41, 0, 90}, {45, 3, 90}, {47, 6, 90}, {50, 10, 90}, {45, 14, 90}}},
                      {5, {{39, 2, 90}, {39, 6, 90}, {39, 9, 90}, {39, 12, 90}, {39, 15, 90}}},
                      {5, {{56, 0, 90}, {56, 3, 90}, {56, 7, 90}, {56, 10, 90}, {56, 13, 90}}}};
};
inline bool valid(const Scene &s) {
  for (auto &a : s.parts)
    if (a.program > 127 || a.output > 15 || a.channel > 15 || a.bank > 16383 || a.transpose < -48 ||
        a.transpose > 48 || a.scale < -1 || a.scale > 11 || a.arp > 1 || a.slot > 3)
      return false;
  return s.split > 0 && s.split < 128;
}
inline bool valid(const Pulse &p) {
  if (!p.count || p.count > 5 || p.tempo < 30 || p.tempo > 240)
    return false;
  unsigned seen = 0;
  for (unsigned j = 0; j < p.count; ++j) {
    unsigned i = p.meters[j];
    if (i > 4 || (seen & (1u << i)))
      return false;
    seen |= 1u << i;
  }
  for (unsigned j = 0; j < 5; ++j)
    if (p.accents[j] >= (1u << beatsPerBar[j]))
      return false;
  return true;
}
inline bool valid(const Profile &p) {
  if (p.count < 25 || p.count > 88 || p.first + p.count > 128 || p.pedals > 3 || p.sustain >= 120 ||
      p.modifier >= 120 || p.middle >= 120 || (p.pedals >= 2 && p.sustain == p.modifier) ||
      (p.pedals >= 3 && (p.sustain == p.middle || p.modifier == p.middle)) || p.recordPedal > 1 ||
      p.lights > 1 || p.enabled > 1 || p.hasStored > 1 || p.drumBase < 27 || p.drumBase > 84 ||
      p.saved >> 24 || !valid(p.pulse) || !valid(p.stored) || !valid(p.scene) ||
      p.scene.split <= p.first || p.scene.split >= p.first + p.count)
    return false;
  for (unsigned i = 0; i < 24; ++i)
    if ((p.saved & (1u << i)) && !valid(p.presets[i]))
      return false;
  for (int i = 0; i < 13; ++i) {
    auto &pattern = i < 8 ? p.arps[i / 4][i % 4] : p.loops[i - 8];
    if (pattern.count > maxHits)
      return false;
    for (unsigned j = 0; j < pattern.count; ++j) {
      auto x = pattern.hits[j];
      if (x.step > 15 || !x.velocity || x.velocity > 127 ||
          (i < 8 ? x.key < -225 || x.key > 225 : x.key < 27 || x.key > 87))
        return false;
    }
  }
  return true;
}

// R164 project payload P85, version 1. Field-wise LE. Never serialize
// native padding, held contacts, output handles or a running clock.
namespace wire {
struct Writer {
  Byte *data;
  size_t size, at = 0;
  template <class T> void operator()(const T &x) {
    for (unsigned i = 0; i < sizeof(T); ++i, ++at)
      if (at < size)
        data[at] = Byte(uint64_t(x) >> (8 * i));
  }
};
struct Reader {
  const Byte *data;
  size_t size, at = 0;
  template <class T> void operator()(T &x) {
    uint64_t v = 0;
    for (unsigned i = 0; i < sizeof(T); ++i, ++at)
      if (at < size)
        v |= uint64_t(data[at]) << (8 * i);
    x = static_cast<T>(v);
  }
};
template <class IO, class P> bool transfer(IO &io, P &p) {
  uint32_t tag = 0x01353850u;
  io(tag);
  if (tag != 0x01353850u)
    return false;
  io(p.device);
  io(p.first);
  io(p.count);
  io(p.pedals);
  io(p.sustain);
  io(p.modifier);
  io(p.middle);
  io(p.recordPedal);
  io(p.lights);
  io(p.enabled);
  io(p.drumBase);
  auto scene = [&](auto &s) {
    io(s.split);
    for (auto &a : s.parts) {
      io(a.program);
      io(a.output);
      io(a.channel);
      io(a.bank);
      io(a.transpose);
      io(a.scale);
      io(a.arp);
      io(a.slot);
    }
  };
  scene(p.scene);
  io(p.saved);
  for (unsigned i = 0; i < 24; ++i)
    if (p.saved & (1u << i))
      scene(p.presets[i]);
  auto pulse = [&](auto &b) {
    io(b.tempo);
    io(b.count);
    for (auto &m : b.meters)
      io(m);
    for (auto &a : b.accents)
      io(a);
  };
  pulse(p.pulse);
  io(p.hasStored);
  pulse(p.stored);
  for (unsigned i = 0; i < 13; ++i) {
    auto &pattern = i < 8 ? p.arps[i / 4][i % 4] : p.loops[i - 8];
    io(pattern.count);
    if (pattern.count > maxHits)
      return false;
    for (unsigned j = 0; j < pattern.count; ++j) {
      auto &x = pattern.hits[j];
      io(x.key);
      io(x.step);
      io(x.velocity);
    }
  }
  return io.at <= io.size;
}
} // namespace wire
constexpr size_t maxBytes = 4 + 8 + 10 + 25 * 19 + 4 + 25 + 13 * (1 + 4 * maxHits);
inline size_t save(const Profile &p, Byte *dst, size_t capacity) {
  wire::Writer w{dst, capacity};
  return dst && valid(p) && wire::transfer(w, p) ? w.at : 0;
}
// Supply separate staging storage. Only attach it after load succeeds.
inline bool load(Profile &staging, const Byte *src, size_t size) {
  wire::Reader r{src, size};
  return src && size <= maxBytes && wire::transfer(r, staging) && r.at == size && valid(staging);
}
} // namespace p85
