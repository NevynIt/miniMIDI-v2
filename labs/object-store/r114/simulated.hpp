#pragma once
#include "disk.hpp"
#include <cstring>
// Explicit test build only. This empty queue binds exactly one synthetic
// sector image and cannot issue a hardware I/O request.
namespace r114::sim {
#include "simcard.h"
struct Pending {
  uint64_t token;
  uint32_t lba, first;
  bool timed;
};
inline Pending work{};
inline bool start(void *, uint64_t token, uint32_t lba) {
  if (work.token || lba >= 832)
    return false;
  work = {token, lba, 0, false};
  return true;
}
inline void cancel(void *, uint64_t token) {
  if (work.token == token)
    work = {};
}
inline Reader reader() { return {832, nullptr, start, cancel, true}; }
inline void step(uint32_t now) {
  if (!work.token)
    return;
  if (!work.timed) {
    work.first = now;
    work.timed = true;
  }
  // A repeatable long wait on the first sector. No sleep in the callback.
  if (now - work.first < (work.lba ? 100u : 7000u))
    return;
  static uint8_t sector[512];
  const uint32_t at = work.lba * 512;
  std::memset(sector, 0, 512);
  if (work.lba == 831)
    std::memcpy(sector, tail, 512);
  else if (at < sizeof(prefix)) {
    auto n = sizeof(prefix) - at;
    std::memcpy(sector, prefix + at, n < 512 ? n : 512);
  }
  const auto token = work.token;
  work = {};
  complete(token, sector);
}
} // namespace r114::sim
