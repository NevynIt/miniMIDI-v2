#pragma once
#include <stdint.h>

// All calls on the TinyUSB owner core, in foreground. The reader queues work
// only. It never receives the shared USB buffer or an address on host storage.
namespace r114 {
constexpr uint32_t sector_size = 512, timeout_us = 250000;
struct Reader {
  uint32_t sectors;
  void *ctx;
  bool (*start)(void *, uint64_t token, uint32_t lba);
  void (*cancel)(void *, uint64_t token);
  bool synthetic = false;
};
struct Counters {
  uint32_t reads[2], failures, cancelled, stale, timeouts, resets;
};
bool bind(Reader source); // Before USB mount, verified and write-locked.
void disconnect();        // tud_umount_cb
void removed();           // Lost or changed media. Rebind only while detached.
void poll(uint32_t now_us);
bool complete(uint64_t token,
              const uint8_t *sector512); // null for an I/O error
Counters stats();
} // namespace r114
void pico_drive_mount(); // Retain Live's existing tud_mount_cb.
