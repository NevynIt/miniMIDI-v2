// MIT · miniMIDI. Reuses USB Descriptors' pico-drive flash image and callbacks.
#include "disk.hpp"
#include "tusb.h"
#include <cstring>

namespace flash {
#include "drive_image.h"
static_assert(sizeof(image) <= sectors * 512u);
} // namespace flash
static_assert(CFG_TUD_MSC_EP_BUFSIZE == 512);

namespace {
using namespace r114;
struct Drive {
  bool ejected, prevent;
};
struct Request {
  uint64_t token;
  void *out;
  uint32_t offset, size, since;
  bool timed;
};
Drive drives[2];
Reader card{};
Request request{};
uint64_t sequence;
Counters counters{};
bool connected;
bool valid(uint8_t lun) {
  if (lun < 2)
    return true;
  tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x25, 0);
  return false;
}
bool ready(uint8_t lun) {
  if (!valid(lun))
    return false;
  if (connected && !drives[lun].ejected && (!lun || card.sectors))
    return true;
  tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3a, 0);
  return false;
}
uint32_t count(uint8_t lun) { return lun ? card.sectors : flash::sectors; }
bool in_range(uint8_t lun, uint32_t lba, uint32_t blocks) {
  if (!ready(lun))
    return false;
  if (lba < count(lun) && blocks <= count(lun) - lba)
    return true;
  tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x21, 0);
  return false;
}
void cancel() {
  if (!request.token)
    return;
  auto token = request.token;
  request = {};
  ++counters.cancelled;
  card.cancel(card.ctx, token);
}
int32_t io_error() {
  ++counters.failures;
  tud_msc_set_sense(1, SCSI_SENSE_MEDIUM_ERROR, 0x11, 0);
  return TUD_MSC_RET_ERROR;
}
} // namespace

namespace r114 {
bool bind(Reader source) {
  if (connected || request.token || !source.sectors || !source.start ||
      !source.cancel)
    return false;
  card = source;
  return true;
}
void disconnect() {
  connected = false;
  cancel();
}
void removed() {
  const bool waiting = request.token;
  cancel();
  card = {};
  if (waiting) {
    ready(1);
    tud_msc_async_io_done(TUD_MSC_RET_ERROR, false);
  }
}
void poll(uint32_t now) {
  if (!request.token)
    return;
  if (!request.timed) {
    request.since = now;
    request.timed = true;
  } else if (uint32_t(now - request.since) >= timeout_us) {
    ++counters.timeouts;
    cancel();
    tud_msc_async_io_done(io_error(), false);
  }
}
bool complete(uint64_t token, const uint8_t *sector) {
  if (!token || token != request.token) {
    ++counters.stale;
    return false;
  }
  const auto r = request;
  request = {};
  if (!sector)
    return tud_msc_async_io_done(io_error(), false);
  // The pinned driver discards deferred submissions across BOT and bus reset.
  std::memcpy(r.out, sector + r.offset, r.size);
  ++counters.reads[1];
  return tud_msc_async_io_done(int32_t(r.size), false);
}
Counters stats() { return counters; }
} // namespace r114

void pico_drive_mount() {
  cancel();
  drives[0] = drives[1] = {};
  connected = true;
}

extern "C" {
// Called from the pinned MSC class on bus/configuration change and BOT reset.
void r114_msc_reset(bool bus) {
  ++counters.resets;
  cancel();
  if (bus)
    connected = false;
}
bool r114_msc_read_range(uint8_t lun, uint32_t lba, uint16_t blocks) {
  return in_range(lun, lba, blocks);
}
uint8_t tud_msc_get_maxlun_cb() { return 2; } // TinyUSB decrements on EP0.
void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor[8], uint8_t product[16],
                        uint8_t rev[4]) {
  std::memcpy(vendor, "miniMIDI", 8);
  std::memcpy(product,
              lun == 0         ? "Launcher flash  "
              : card.synthetic ? "TEST IMAGE ONLY "
                               : "Whole SD card   ",
              16);
  std::memcpy(rev, "1.14", 4);
}
bool tud_msc_test_unit_ready_cb(uint8_t lun) { return ready(lun); }
void tud_msc_capacity_cb(uint8_t lun, uint32_t *blocks, uint16_t *size) {
  *blocks = ready(lun) ? count(lun) : 0;
  *size = 512;
}
bool tud_msc_prevent_allow_medium_removal_cb(uint8_t lun, uint8_t prevent,
                                             uint8_t) {
  if (!valid(lun))
    return false;
  drives[lun].prevent = prevent != 0;
  return true;
}
bool tud_msc_start_stop_cb(uint8_t lun, uint8_t, bool start, bool load) {
  if (!valid(lun))
    return false;
  if (!load)
    return true;
  if (!start && drives[lun].prevent) {
    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x53, 2);
    return false;
  }
  drives[lun].ejected = !start;
  return !start || ready(lun);
}
bool tud_msc_is_writable_cb(uint8_t) { return false; }
int32_t tud_msc_write10_cb(uint8_t lun, uint32_t, uint32_t, uint8_t *,
                           uint32_t) {
  tud_msc_set_sense(lun, SCSI_SENSE_DATA_PROTECT, 0x27, 0);
  return TUD_MSC_RET_ERROR;
}
int32_t tud_msc_scsi_cb(uint8_t lun, const uint8_t command[16], void *,
                        uint16_t size) {
  if (command[0] == 0x35 && !size && ready(lun))
    return 0; // No dirty blocks.
  tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0);
  return -1;
}
int32_t tud_msc_read10_cb(uint8_t lun, uint32_t block, uint32_t off, void *out,
                          uint32_t n) {
  if (!in_range(lun, block, 1))
    return TUD_MSC_RET_ERROR;
  if (!out || !n || off >= 512 || n > 512 - off) {
    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x24, 0);
    return TUD_MSC_RET_ERROR;
  }
  if (!lun) {
    const uint32_t pos = block * 512 + off;
    uint32_t stored = pos < sizeof flash::image ? sizeof flash::image - pos : 0;
    if (stored > n)
      stored = n;
    if (stored)
      std::memcpy(out, flash::image + pos, stored);
    std::memset(static_cast<uint8_t *>(out) + stored, 0, n - stored);
    ++counters.reads[0];
    return int32_t(n);
  }
  if (request.token || sequence == UINT64_MAX)
    return io_error();
  request = {++sequence, out, off, n, 0, false};
  if (!card.start(card.ctx, request.token, block)) {
    request = {};
    return io_error();
  }
  return TUD_MSC_RET_ASYNC;
}
}
