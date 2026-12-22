#pragma once
#include "media.hpp"
#include "rig.hpp"
#include "ff.h"
#include "diskio.h"

namespace pizero {
static r163::Ports *reader;
extern "C" DSTATUS disk_status(BYTE d) {
  return !d && reader && reader->sd.generation ? 0 : STA_NOINIT;
}
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
extern "C" DRESULT disk_ioctl(BYTE, BYTE, void *) { return RES_PARERR; }
extern "C" DRESULT disk_read(BYTE d, BYTE *out, LBA_t lba, UINT count) {
  if (disk_status(d))
    return RES_NOTRDY;
  while (count--) {
    if (reader->prefetch(SD, lba) != Code::Ok ||
        reader->devices.graph.access(reader->sd, false, lba * 512, out, 512) != Code::Ok)
      return RES_ERROR;
    out += 512;
    ++lba;
  }
  return RES_OK;
}
// Only copy an explicit root file to an inactive slot. No media reads in render.
inline bool importCard(Media &m, unsigned slot, r163::Ports &io) {
  if (!m.writable(slot) || !io.sd.generation || reader)
    return false;
  FATFS fs{};
  FIL file{};
  reader = &io;
  bool ok = false;
  if (f_mount(&fs, "", 1) == FR_OK && f_open(&file, "CROSSING.MMP", FA_READ) == FR_OK) {
    auto length = f_size(&file);
    unsigned start = Media::offset(slot);
    if (length >= mm161::Header && length <= capacity && Media::erase(start, capacity)) {
      Byte block[2048];
      unsigned pos = 0;
      while (pos < length) {
        UINT n = std::min<unsigned>(sizeof block, length - pos), got = 0;
        if (f_read(&file, block, n, &got) != FR_OK || n != got ||
            !Media::put(start + pos, block, n))
          break;
        pos += n;
      }
      Media::Project pr;
      ok = pos == length && m.validate(slot, pr) && pr.bytes() == length;
    }
    f_close(&file);
  }
  f_mount(nullptr, "", 0);
  reader = nullptr;
  return ok;
}
} // namespace pizero
