#pragma once
#include "shield.hpp"
#include "pico/multicore.h"
static bool done, good;
static bool complete(uint8_t a, const tuh_msc_complete_data_t *x) {
  good = a == drive && x->csw->signature == MSC_CSW_SIGNATURE &&
         !x->csw->status && !x->csw->data_residue && x->csw->tag == x->cbw->tag;
  done = true;
  return true;
}
struct Stick : files::Device {
  alignas(4) uint8_t bounce[8192];
  unsigned epoch{}, sectorReads{}, sectorWrites{}, maxBlock{}, gap{}, last{},
      progress{};
  bool fault{}, enabled{};
  bool (*permit)(unsigned, const uint8_t *, unsigned){};
  void (*service)(){};
  uint32_t us() override { return time_us_32(); }
  bool same() {
    return !lost && !fault && !aborting && drive && tuh_msc_mounted(drive);
  }
  uint32_t session() override { return same() ? epoch : 0; }
  void stop() override {
    enabled = false;
    epoch = 0;
  }
  bool pump() override {
    ::pump();
    if (service)
      service();
    unsigned t = us();
    gap = std::max(gap, t - last);
    last = t;
    return same();
  }
  bool wait(bool queued) {
    unsigned start = us();
    while (queued && !lost && !done && us() - start < 1800000)
      poll();
    if (!queued || lost || !done || !good) {
      fault = true;
      enabled = false;
      say("HOLD queued=%u lost=%u done=%u status=%u reads=%u writes=%u", queued,
          lost, done, good, sectorReads, sectorWrites);
    }
    good = done = false;
    maxBlock = std::max(maxBlock, unsigned(us() - start));
    return same() && !cancelled;
  }
  bool ready() {
    return same() && tuh_msc_ready(drive) &&
           wait(tuh_msc_test_unit_ready(drive, 0, complete, 0));
  }
  bool start() override {
    static unsigned generation;
    enabled = false;
    last = us();
    if (!same() || cfgCRC != 0xe6f42f3a ||
        tuh_msc_get_block_count(drive, 0) != 3915776)
      return false;
    uint8_t serial[128]{};
    if (tuh_descriptor_get_serial_string_sync(
            drive, 0x409, serial, sizeof serial) != XFER_RESULT_SUCCESS ||
        serial[0] <= 2 || serial[0] > sizeof serial || serial[1] != 3)
      return false;
    unsigned hash = 2166136261u;
    for (unsigned i = 2; i < serial[0]; i += 2)
      hash = (hash ^ serial[i]) * 16777619u;
    if (hash != 0x0f5357ea || !ready() || !ready())
      return false;
    capacity = 3915776;
    epoch = ++generation;
    return true;
  }
  bool get(uint32_t pos, uint8_t *p, unsigned n) override {
    if (!session() || !n || pos >= capacity || n > capacity - pos)
      return false;
    while (n) {
      unsigned k = std::min(n, 16u);
      if (!poll() || !tuh_msc_ready(drive) ||
          !wait(tuh_msc_read10(drive, 0, bounce, pos, k, complete, 0)))
        return false;
      memcpy(p, bounce, k * 512);
      sectorReads += k;
      pos += k;
      p += 512 * k;
      n -= k;
    }
    return true;
  }
#if !FF_FS_READONLY
  bool writable() override { return enabled && session() && !cancelled; }
  bool put(uint32_t pos, const uint8_t *p, unsigned n) override {
    if (!writable() || !permit || !permit(pos, p, n)) {
      enabled = false;
      fault = true;
      return false;
    }
    while (n) {
      unsigned k = std::min(n, 16u);
      memcpy(bounce, p, 512 * k);
      if (!poll() || !writable() || !tuh_msc_ready(drive) ||
          !wait(tuh_msc_write10(drive, 0, bounce, pos, k, complete, 0))) {
        fault = true;
        enabled = false;
        return false;
      }
      sectorWrites += k;
      pos += k;
      p += 512 * k;
      n -= k;
    }
    return true;
  }
  bool flush() override {
    if (writable() && ready())
      return true;
    fault = true;
    enabled = false;
    return false;
  }
#endif
};
static Stick disk;
template <class Fence>
static bool audit(files::Store &v, Fence &g, bool fresh, unsigned expected) {
  bool ok = v.mount(disk) && v.fs.volbase == 32 && v.fs.dirbase == 512 &&
            g.audit(v, fresh) && g.clean && g.entryBytes == 2 &&
            g.volid == 0xb470241c && g.fat == 34 && g.length == 239 &&
            g.csize == 64 && g.data == 544 && g.total == 61177 &&
            g.free == expected;
  v.detach();
  say("AUDIT pass=%u clean=%u free=%u need=%u fresh=%u first=%u slot=%u", ok,
      g.clean, g.free, g.need, fresh, g.first, g.root);
  return ok;
}
extern "C" uint32_t __StackTop[], __StackBottom[];
constexpr unsigned paint = 0xa537cd62;
static void markStack() {
  uintptr_t sp;
  asm volatile("mov %0, sp" : "=r"(sp));
  for (volatile uint32_t *p = __StackBottom + 16; uintptr_t(p) + 128 < sp; ++p)
    *p = paint;
}
static unsigned stackUsed() {
  volatile uint32_t *p = __StackBottom + 16;
  while (p < __StackTop && *p == paint)
    ++p;
  return uintptr_t(__StackTop) - uintptr_t(p);
}
extern "C" void r102_frame_done(uint32_t, uint32_t dt) {
  ++frames;
  cost += dt;
  if (dt > high)
    high = dt;
}
