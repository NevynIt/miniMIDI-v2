// The same callbacks drive the offline workbench. The browser has no DCD,
// permissions, address selector, device handle, or writable backing store.
#include "disk.hpp"
#include "simulated.hpp"
#include "tusb.h"

namespace {
uint8_t block[512];
int32_t received;
uint32_t fault;
} // namespace
extern "C" {
bool tud_msc_async_io_done(int32_t n, bool) {
  received = n;
  return true;
}
bool tud_msc_set_sense(uint8_t, uint8_t key, uint8_t asc, uint8_t ascq) {
  fault = uint32_t(key) << 16 | uint32_t(asc) << 8 | ascq;
  return true;
}
void mount(int present) {
  r114::disconnect();
  r114::removed();
  if (present)
    r114::bind(r114::sim::reader());
  pico_drive_mount();
}
uint32_t capacity(uint8_t lun) {
  uint16_t sector;
  uint32_t size;
  tud_msc_capacity_cb(lun, &size, &sector);
  return size;
}
void eject(uint8_t lun, int load) { tud_msc_start_stop_cb(lun, 0, load, true); }
uint32_t mutation(uint8_t lun) {
  fault = 0;
  tud_msc_write10_cb(lun, 0, 0, block, 512);
  return fault;
}
uint8_t *sector(uint8_t lun, uint32_t lba) {
  received = 0;
  int32_t n = tud_msc_read10_cb(lun, lba, 0, block, 512);
  if (n == TUD_MSC_RET_ASYNC) {
    r114::sim::step(0);
    r114::sim::step(7000);
    n = received;
  }
  return n == 512 ? block : nullptr;
}
}
