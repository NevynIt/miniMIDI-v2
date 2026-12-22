#pragma once
#include "client.hpp"
#include <array>
#include <map>
namespace files {
using Block = std::array<uint8_t, 512>;
// Synthetic block devices. Timing values only exercise the poll/deadline logic.
struct Model : Device {
  std::map<unsigned, Block> map;
  Shield lock{};
  unsigned generation = 0, now = 0, failAt = 0, prog = 0, width = 0;
  bool inserted = true, shortRead = false, ready = false, writing = false,
       changed = false;
  unsigned fat, root, step;
  void init(bool sd, bool full = false) {
    capacity = sd ? 61951936 : 3915776;
    width = sd ? 1 : 4;
    unsigned v = sd ? 2048 : 32, span = sd ? 15117 : 239, spc = sd ? 32 : 64,
             res = sd ? 2534 : 2;
    fat = v + res;
    root = fat + 2 * span;
    step = sd ? 4 : 2;
    auto m = map[0].data();
    auto b = map[v].data();
    m[450] = sd ? 12 : 6;
    tide::le(m + 454, v);
    tide::le(m + 458, capacity - v);
    tide::le(m + 510, 0xaa55, 2);
    memcpy(b,
           "\xeb\x3c\x90"
           "TESTFAT ",
           11);
    tide::le(b + 11, 512, 2);
    b[13] = spc;
    tide::le(b + 14, res, 2);
    b[16] = 2;
    b[21] = 0xf8;
    tide::le(b + 28, v);
    tide::le(b + 32, capacity - v);
    tide::le(b + 510, 0xaa55, 2);
    if (sd) {
      tide::le(b + 36, span);
      tide::le(b + 44, 2);
      tide::le(b + 48, 1, 2);
      tide::le(b + 50, 6, 2);
      memcpy(b + 82, "FAT32   ", 8);
      auto q = map[v + 1].data();
      tide::le(q, 0x41615252);
      tide::le(q + 484, 0x61417272);
      tide::le(q + 488, 0xffffffff);
      tide::le(q + 492, 0xffffffff);
      tide::le(q + 508, 0xaa550000);
    } else {
      tide::le(b + 17, 512, 2);
      tide::le(b + 22, span, 2);
      memcpy(b + 54, "FAT16   ", 8);
    }
    for (auto start : {fat, fat + span}) {
      auto p = map[start].data();
      tide::le(p, sd ? 0xffffff8 : 0xfff8, step);
      for (unsigned j = 1; j <= 3; j++)
        tide::le(p + j * step, sd ? 0xfffffff : 0xffff, step);
      if (full)
        for (unsigned j = 4; j < span * 512 / step; j++)
          tide::le(map[start + j * step / 512].data() + j * step % 512,
                   sd ? 0xfffffff : 0xffff, step);
    }
    auto r = map[root].data();
    memcpy(r, "OLD     WAV", 11);
    r[11] = 32;
    tide::le(r + 26, 3, 2);
    tide::le(r + 28, 512);
    map[root + (sd ? 0 : 32) + spc].fill(42);
  }
  bool start() override {
    ready = inserted;
    cancelled = false;
    generation++;
    return ready;
  }
  void stop() override {
    ready = writing = false;
    generation++;
  }
  uint32_t session() override { return ready ? generation : 0; }
  bool pump() override {
    now++;
    return inserted;
  }
  uint32_t us() override { return now; }
  bool writable() override { return ready && writing; }
  bool get(uint32_t l, uint8_t *p, unsigned n) override {
    if (!ready || l >= capacity || n > capacity - l)
      return false;
    if (shortRead) {
      // A packet arrived, but the transfer ended before the sector boundary.
      memset(p, 0x5a, 64);
      return false;
    }
    while (n) {
      unsigned k = std::min(n, width);
      now += width == 1 ? 350 : 2000 + 8000 * k;
      for (unsigned i = 0; i < k; i++, l++, p += 512) {
        auto it = map.find(l);
        if (it == map.end())
          memset(p, 0, 512);
        else
          memcpy(p, it->second.data(), 512);
      }
      if (!poll())
        return false;
      n -= k;
    }
    return true;
  }
  bool put(uint32_t l, const uint8_t *p, unsigned n) override {
    if (!writable() || !lock.permitted(*this, l, p, n))
      return false;
    for (unsigned i = 0; i < n; ++i) {
      if (++prog == failAt)
        return false;
      now += 1500;
      memcpy(map[l + i].data(), p + 512 * i, 512);
    }
    return true;
  }
  bool flush() override {
    now += 50;
    return writable();
  }
};
} // namespace files
