#pragma once
#include "player.hpp"
#include <new>
#ifndef R163_REPLAY
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#endif

namespace pizero {
using Byte = uint8_t;
constexpr unsigned tapeSize = 409600, capacity = 524288, sector = 4096,
                   prefs = tapeSize + 2 * capacity, total = prefs + 2 * sector;
#ifdef R163_REPLAY
alignas(4096) Byte scratch[total];
#else
extern "C" const Byte crossing_mmp[], crossing_end[], scratch[total];
#endif
// Single core, SRAM buffers. The flash region belongs to the image and is
// reset by installation. Never accept an offset into code or factory data.
struct Media {
  using Project = mm161::Project;
  using Source = mm161::Source;
  using Sink = mm161::Sink;
  Source factory;
  unsigned active = 0, selected = 0, journal = 0, revision = 0;
  bool withBank{};
  static bool erase(unsigned at, unsigned n) {
    if (at >= total || n > total - at || ((at | n) % sector))
      return false;
    for (; n; n -= sector, at += sector) {
#ifdef R163_REPLAY
      memset(scratch + at, 255, sector);
#else
      watchdog_update();
      auto irq = save_and_disable_interrupts();
      flash_range_erase(uintptr_t(scratch + at) - XIP_BASE, sector);
      restore_interrupts(irq);
#endif
    }
    return true;
  }
  static bool put(unsigned at, const Byte *src, unsigned n) {
    if (at >= total || n > total - at)
      return false;
    while (n) {
      Byte buf[256];
      unsigned page = at & ~255u, d = at - page, k = std::min(n, 256 - d);
      memcpy(buf, scratch + page, sizeof buf);
      for (unsigned j = 0; j < k; j++)
        if (buf[d + j] != 255)
          return false;
      memcpy(buf + d, src, k);
#ifdef R163_REPLAY
      memcpy(scratch + page, buf, sizeof buf);
#else
      watchdog_update();
      auto irq = save_and_disable_interrupts();
      flash_range_program(uintptr_t(scratch + page) - XIP_BASE, buf, 256);
      restore_interrupts(irq);
#endif
      if (memcmp(scratch + page, buf, 256))
        return false;
      src += k;
      n -= k;
      at += k;
    }
    return true;
  }
  static unsigned page(uint32_t id, uint32_t k) {
    return id >= 1 && id <= 2 && k < 100 ? ((id - 1) * 100 + k) * 2048 : total;
  }
  static mm160::Store store() {
    return {
        nullptr, 100,
        [](void *, uint32_t id, uint32_t k, Byte *out) {
          unsigned at = page(id, k);
          if (at == total)
            return false;
          memcpy(out, scratch + at, 2048);
          return true;
        },
        [](void *, uint32_t id, uint32_t k, const Byte *in) { return put(page(id, k), in, 2048); },
        [](void *, uint32_t) { return true; }};
  }
  struct Writer {
    unsigned base, size;
    Sink sink() {
      return {this, size,
              [](void *ctx, uint32_t off, const Byte *p, unsigned n) {
                auto &w = *static_cast<Writer *>(ctx);
                return off < w.size && n <= w.size - off && put(w.base + off, p, n);
              },
              [](void *) { return true; }};
    }
  };
  static unsigned offset(unsigned slot) { return tapeSize + (slot - 1) * capacity; }
  bool writable(unsigned slot) const {
    return slot >= 1 && slot <= 2 && slot != active && slot != selected;
  }
  Source source(unsigned slot) const {
    if (!slot)
      return factory;
    if (slot > 2)
      return {};
    auto bytes = scratch + offset(slot);
    auto n = mm161::le(bytes + 4);
    return n <= capacity ? Source::bytes(bytes, n) : Source{};
  }
  bool validate(unsigned slot, Project &pr) const {
    if (pr.open(source(slot)) != mm161::Status::ok)
      return false;
    for (auto name : {"player.bin", "graph.pb", "song.bin", "Wood.wav", "Dusk.wav"})
      if (!pr.find(name))
        return false;
    return true;
  }
  unsigned save(mm164::Player &p, unsigned slot) {
    if (!writable(slot) || !erase(offset(slot), capacity))
      return 0;
    Writer w{offset(slot), capacity};
    auto n = p.save(w.sink(), p.project.version() + 1);
    Project check;
    return n && validate(slot, check) && n == check.bytes() ? n : 0;
  }
  void recover() {
    revision = selected = journal = 0;
    withBank = false;
    for (unsigned i = 0; i < 2; i++) {
      Project pr;
      char name[36];
      if (pr.open(Source::bytes(scratch + prefs + i * sector, sector), true) != mm161::Status::ok ||
          pr.version() <= revision || !mm161::bootName(pr, name))
        continue;
      bool external = !strcmp(name,"SDA.mmp") || !strcmp(name,"SDB.mmp");
      if(external) memmove(name,name+2,6);
      unsigned slot = !strcmp(name, "A.mmp") ? 1 : !strcmp(name, "B.mmp") ? 2 : 0;
      if (!slot && strcmp(name, "Crossing.mmp"))
        continue;
      selected = slot;
      withBank = external;
      revision = pr.version();
      journal = i;
    }
  }
  // Only for the cold boot path. References remain bound to the same storage.
  bool boot(mm164::Player &p, const char *&fault) {
    recover();
    if (p.open(source(selected))) {
      active = selected;
      return true;
    }
    fault = p.error;
    active = 0;
    p.~Player();
    memset(static_cast<void *>(&p), 0, sizeof p);
    new (&p) mm164::Player({nullptr, nullptr, nullptr, store()});
    return p.open(factory);
  }
  bool choose(unsigned slot, bool external=false) {
    Project pr;
    if (!validate(slot, pr) || revision == UINT32_MAX)
      return false;
    Writer w{prefs + (1 - journal) * sector, sector};
    if (!erase(w.base, sector) || !mm161::useAtBoot(w.sink(), revision + 1,
                                                    slot == 1   ? (external ? "SDA.mmp" : "A.mmp")
                                                    : slot == 2 ? (external ? "SDB.mmp" : "B.mmp")
                                                                : "Crossing.mmp",
                                                    pr))
      return false;
    recover();
    return selected == slot && withBank == external;
  }
};
} // namespace pizero
