#pragma once
#include "ff.h"
#include "diskio.h"
#ifndef R163_REPLAY
#include "hardware/watchdog.h"
#include "tusb.h"
#endif
namespace stick {
using namespace crossing;
static Ports *owner;
static uint32_t epoch;
static uint8_t address;
static unsigned limit;
static bool good;
static bool live() {
  auto s = owner->devices.get(drive);
  return good && s && s->endpoint.epoch == epoch;
}
#ifdef R163_REPLAY
static uint8_t disk[2048][512];
static bool sector(unsigned lba, uint8_t *b, bool write) {
  if (write)
    memcpy(disk[lba], b, 512);
  else
    memcpy(b, disk[lba], 512);
  return true;
}
#else
alignas(4) static uint8_t buffer[512];
static int result;
static unsigned token;
static bool complete(uint8_t a, const tuh_msc_complete_data_t *d) {
  if (d->user_arg == token && a == address)
    result = d->csw && !d->csw->status && !d->csw->data_residue ? 1 : -1;
  return true;
}
static bool sector(unsigned lba, uint8_t *b, bool write) {
  if (!tuh_msc_ready(address))
    return false;
  if (write)
    memcpy(buffer, b, 512);
  result = 0;
  ++token;
  if (!(write ? tuh_msc_write10(address, 0, buffer, lba, 1, complete, token)
              : tuh_msc_read10(address, 0, buffer, lba, 1, complete, token)))
    return false;
  uint32_t start = time_us_32();
  while (!result && live() && time_us_32() - start < 300000)
    tuh_task_ext(0, false);
  if (result != 1 || !live())
    return false;
  if (!write)
    memcpy(b, buffer, 512);
  watchdog_update();
  return true;
}
#endif
extern "C" DSTATUS disk_status(BYTE d) { return !d && live() ? 0 : STA_NOINIT; }
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
static DRESULT transfer(BYTE d, BYTE *b, LBA_t off, UINT count, bool w) {
  if (d || !count || off >= limit || count > limit - off)
    return RES_PARERR;
  for (unsigned i = 0; i < count; i++)
    if (!live() || !sector(off + i, b + 512 * i, w)) {
      good = false;
      return RES_ERROR;
    }
  return RES_OK;
}
extern "C" DRESULT disk_read(BYTE d, BYTE *b, LBA_t o, UINT n) {
  return transfer(d, b, o, n, false);
}
extern "C" DRESULT disk_write(BYTE d, const BYTE *b, LBA_t o, UINT n) {
  return transfer(d, const_cast<BYTE *>(b), o, n, true);
}
extern "C" DRESULT disk_ioctl(BYTE d, BYTE op, void *b) {
  if (disk_status(d))
    return RES_NOTRDY;
  if (op == GET_SECTOR_COUNT)
    *static_cast<LBA_t *>(b) = limit;
  else if (op == GET_BLOCK_SIZE)
    *static_cast<DWORD *>(b) = 1;
  else if (op != CTRL_SYNC)
    return RES_PARERR;
  return RES_OK;
}
static bool select(Rig &r) {
  owner = &r.io;
  auto s = owner->devices.get(drive);
  if (!s || owner->drive.pending)
    return false;
  epoch = s->endpoint.epoch;
  address = owner->devices.hub.find(epoch)->address;
  limit = tuh_msc_get_block_count(address, 0);
  return good = true;
}
static bool save(Rig &r) {
  if (!r.p.graph.muted() || !select(r))
    return false;
  static FATFS fs;
  static FIL file;
  if (f_mount(&fs, "", 1) != FR_OK)
    return false;
  char path[16];
  bool opened = false;
  for (unsigned i = 0; i < 100; i++) {
    snprintf(path, sizeof path, "CROSS%02u.MMP", i);
    auto rc = f_open(&file, path, FA_CREATE_NEW | FA_WRITE | FA_READ);
    if (rc == FR_OK) {
      opened = true;
      break;
    }
    if (rc != FR_EXIST)
      break;
  }
  bool ok = false;
  if (opened) {
    auto n = r.p.save({nullptr, 600000,
                       [](void *, uint32_t off, const Byte *src, unsigned len) {
                         UINT wrote;
                         return f_lseek(&file, off) == FR_OK &&
                                f_tell(&file) == off &&
                                f_write(&file, src, len, &wrote) == FR_OK &&
                                wrote == len;
                       },
                       [](void *) { return f_sync(&file) == FR_OK; }},
                      r.p.project.version() + 1);
    static mm161::Project check;
    ok = n && f_size(&file) == n &&
         check.open(
             {nullptr, n, epoch, [](void *) { return live() ? epoch : 0u; },
              [](void *, uint32_t off, Byte *dst, unsigned len) {
                UINT got;
                return f_lseek(&file, off) == FR_OK &&
                       f_read(&file, dst, len, &got) == FR_OK && got == len;
              }},
             true) == mm161::Status::ok;
    ok = f_close(&file) == FR_OK && ok;
  }
  f_mount(nullptr, "", 0);
  return ok;
}
} // namespace stick
