#pragma once
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "reader.h"
#include "shield.hpp"
extern "C" uint32_t sd_speed();
extern "C" bool read_sd_yield(uint32_t, uint8_t *, bool (*)(void *), void *);
extern "C" bool sd_id(uint8_t *, uint32_t *);
#if !FF_FS_READONLY
extern "C" bool sd_sync();
extern "C" bool sd_protect_commands();
extern "C" bool sd_program(uint32_t, const uint8_t *);
#endif
namespace files {
// RP2040-PiZero only. One owner. A new card needs CMD0 and identification
// before it can return any data. Any failed transfer expires this session.
struct PiZero : Device {
  unsigned generation{}, maxBlock{}, crcCID{}, sectorReads{}, sectorWrites{};
  bool online{};
  bool (*service)(){};
  uint32_t us() override { return time_us_32(); }
  uint32_t session() override { return online && sd_ready() ? generation : 0; }
  bool pump() override {
    watchdog_update();
    return !service || service();
  }
  void stop() override {
    online = false;
#if !FF_FS_READONLY
    fence = nullptr;
#endif
    close_sd();
  }
  bool fault() {
    stop();
    return false;
  }
  bool same() {
    uint8_t cid[16];
    uint32_t size = 0;
    if (!session() || !sd_id(cid, &size) || size != capacity ||
        ~samples::update(~0u, cid, 16) != crcCID)
      return fault();
    return true;
  }
  bool start() override {
    stop();
    cancelled = false;
    char info[110];
    mount_sd(info, sizeof info);
    uint8_t cid[16];
    if (!sd_ready() || !sd_id(cid, &capacity) || !capacity || !poll() ||
        generation == UINT32_MAX)
      return fault();
    crcCID = ~samples::update(~0u, cid, 16);
    ++generation;
    online = true;
    maxBlock = sectorReads = sectorWrites = 0;
    return same();
  }
  bool get(uint32_t pos, uint8_t *p, unsigned n) override {
    if (!session() || !p || !n || pos >= capacity || n > capacity - pos)
      return false;
    for (unsigned i = 0; i < n; ++i) {
      if (!poll())
        return fault();
      auto t = us();
      if (!read_sd_yield(
              pos + i, p + 512 * i,
              [](void *ctx) { return static_cast<PiZero *>(ctx)->poll(); },
              this))
        return fault();
      ++sectorReads;
      maxBlock = std::max(maxBlock, unsigned(us() - t));
    }
    return poll();
  }
#if !FF_FS_READONLY
  Shield *fence{};
  bool writable() override { return session() && fence && !cancelled; }
  bool put(uint32_t pos, const uint8_t *p, unsigned n) override {
    if (!writable() || !fence->permitted(*this, pos, p, n))
      return fault();
    for (unsigned j = 0; j < n; ++j) {
      if (!poll() || !sd_program(pos + j, p + 512 * j))
        return fault();
      ++sectorWrites;
    }
    // Check each filesystem metadata block immediately, before the next
    // request.
    if (!fence->fresh(
            pos >= fence->data ? 2 + (pos - fence->data) / fence->csize : 0)) {
      if (n != 1 || !get(pos, fence->b, 1) || memcmp(p, fence->b, 512))
        return fault();
    }
    return poll();
  }
  bool flush() override { return writable() && poll() && sd_sync(); }
#endif
};
} // namespace files
