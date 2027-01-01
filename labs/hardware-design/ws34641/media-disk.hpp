#pragma once
#include "media.hpp"
#include "reader.h"
extern "C" bool read_sd_yield(uint32_t, uint8_t *, bool (*)(void *), void *);
namespace media {
inline void (*cooperate)();
inline bool poll(void *) {
  if (cooperate)
    cooperate();
  return true;
}
inline bool start() {
  char status[96];
  if (!sd_ready())
    mount_sd(status, sizeof status);
  return sd_ready();
}
} // namespace media
extern "C" DSTATUS disk_initialize(BYTE) { return sd_ready() ? 0 : STA_NOINIT; }
extern "C" DSTATUS disk_status(BYTE d) { return disk_initialize(d); }
extern "C" DRESULT disk_read(BYTE, BYTE *p, LBA_t lba, UINT count) {
  while (count--) {
    media::poll(nullptr);
    if (!read_sd_yield(lba++, p, media::poll, nullptr))
      return RES_ERROR;
    p += 512;
  }
  return RES_OK;
}
extern "C" DRESULT disk_ioctl(BYTE, BYTE, void *) { return RES_PARERR; }
