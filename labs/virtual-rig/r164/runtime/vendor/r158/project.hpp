// PB01 project section. All lengths in bytes, all integers little endian.
#pragma once
#include "graph.hpp"

namespace r158 {
constexpr unsigned sectionSize(unsigned count, unsigned routes) {
  return 18 + 16 * 4 + 78 * count + 6 * routes + 4;
}
constexpr unsigned maxBytes = sectionSize(ports, links);
inline uint32_t checksum(const Byte *data, unsigned n) {
  uint32_t c = ~0u;
  while (n--) {
    c ^= *data++;
    for (int i = 0; i < 8; i++)
      c = (c >> 1) ^ ((0u - (c & 1)) & 0xedb88320u);
  }
  return ~c;
}
inline unsigned save(const Project &p, Byte *bytes, unsigned capacity) {
  const auto size = sectionSize(p.count, p.routes);
  if (!bytes || size > capacity || validate(p) != Code::Ok)
    return 0;
  Byte *it = bytes;
  auto u8 = [&](Byte v) { *it++ = v; };
  auto u16 = [&](uint16_t v) {
    u8(v);
    u8(v >> 8);
  };
  auto u32 = [&](uint32_t v) {
    u16(v);
    u16(v >> 16);
  };
  u32(0x31304250);
  u16(size);
  u32(p.rate);
  u16(p.enabled);
  u8(p.count);
  u8(p.routes);
  for (auto x : p.store)
    u8(x);
  for (auto &z : p.zone) {
    u8(z.low);
    u8(z.high);
    u8(Byte(z.transpose));
    u8(z.velocity);
  }
  for (unsigned i = 0; i < p.count; ++i) {
    auto &q = p.port[i];
    u32(q.key);
    u8(q.caps);
    u8(q.effect);
    u16(q.thru);
    u16(q.thruSystem);
    for (auto x : q.in.cables)
      u16(x);
    u16(q.in.system);
    for (auto x : q.out.channels)
      u16(x);
    u16(q.out.system);
  }
  for (unsigned i = 0; i < p.routes; ++i) {
    auto &a = p.audio[i];
    u8(a.from);
    u8(a.to);
    u8(a.sideIn);
    u8(a.sideOut);
    u16(a.gain);
  }
  u32(checksum(bytes, size - 4));
  return unsigned(it - bytes);
}
// On failure discard scratch. Commit only via Graph::apply after success.
inline Code load(const Byte *bytes, unsigned n, Project &scratch) {
  if (!bytes || n < sectionSize(0, 0) || n > maxBytes)
    return Code::Invalid;
  const Byte *it = bytes;
  auto u8 = [&]() { return *it++; };
  auto u16 = [&]() {
    auto x = u8();
    return uint16_t(x | unsigned(u8()) << 8);
  };
  auto u32 = [&]() {
    auto x = u16();
    return x | (uint32_t(u16()) << 16);
  };
  if (u32() != 0x31304250)
    return Code::Format;
  if (u16() != n)
    return Code::Invalid;
  auto rate = u32();
  auto enabled = u16();
  auto count = u8();
  auto routes = u8();
  if (count > ports || routes > links || sectionSize(count, routes) != n)
    return Code::Invalid;
  it = bytes + n - 4;
  if (u32() != checksum(bytes, n - 4))
    return Code::Invalid;
  it = bytes + 14;
  auto &p = scratch;
  p.enabled = enabled;
  p.rate = rate;
  p.count = count;
  p.routes = routes;
  for (auto &x : p.store)
    x = u8();
  for (auto &z : p.zone) {
    z.low = u8();
    z.high = u8();
    z.transpose = int8_t(int(u8() ^ 128) - 128);
    z.velocity = u8();
  }
  for (unsigned i = 0; i < count; ++i) {
    auto &q = p.port[i];
    q = {};
    q.key = u32();
    q.caps = u8();
    q.effect = u8();
    q.thru = u16();
    q.thruSystem = u16();
    for (auto &x : q.in.cables)
      x = u16();
    q.in.system = u16();
    for (auto &x : q.out.channels)
      x = u16();
    q.out.system = u16();
  }
  for (unsigned i = 0; i < routes; ++i) {
    auto &a = p.audio[i];
    a.from = u8();
    a.to = u8();
    a.sideIn = u8();
    a.sideOut = u8();
    a.gain = int16_t(int(u16() ^ 32768) - 32768);
  }
  return validate(p);
}
} // namespace r158
