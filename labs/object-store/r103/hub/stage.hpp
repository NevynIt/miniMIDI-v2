#pragma once
// Only the explicitly identified R34 volume, additive creation only.
// No arbitrary USB writes, paths, repairs, directory replacement or erase.
static_assert(!FF_FS_READONLY && !FF_USE_MKFS && !FF_USE_TRIM);
static constexpr char action[] = "add-night8";
struct Part {
  const char *path;
  const uint8_t *src;
  unsigned size;
  uint32_t crc;
};
#include "stage.h"
alignas(4) static uint8_t compare[8192], old[512], contents[65536];
static unsigned parent, added, syncs;
static bool fresh(unsigned c) {
  return c >= 2 && c < fs.n_fatent && (available[c / 8] & (1u << (c % 8)));
}
// Guard even physical FAT writes. Old chain links are immutable. Only a
// previously unused parent slot and previously free clusters can change.
static bool permitted(const uint8_t *data, unsigned lba, unsigned count) {
  if (lba < 34 || lba >= sectors || !count || count > 16 || count > sectors - lba)
    return false;
  if (lba < 512) {
    if (count != 1 || disk_read(0, old, lba, 1))
      return false;
    unsigned base = (lba - 34) % 239 * 256;
    for (unsigned i = 0; i < 256; i++) {
      unsigned entry = mmb1::le16(data + 2 * i);
      if (entry == mmb1::le16(old + 2 * i))
        continue;
      if (!fresh(base + i) || (entry < 0xfff8 && !fresh(entry)))
        return false;
    }
    return true;
  }
  if (lba < 544)
    return false;
  unsigned cluster = 2 + (lba - 544) / 64;
  if (cluster == parent) {
    if (count != 1 || added || disk_read(0, old, lba, 1))
      return false;
    for (unsigned i = 0; i < 512; i += 32) {
      if (!memcmp(old + i, data + i, 32))
        continue;
      if (added || (old[i] && old[i] != 0xe5) || memcmp(data + i, "NIGHT8     ", 11) ||
          data[i + 11] != AM_DIR || !fresh(mmb1::le16(data + i + 26)))
        return false;
      added++;
    }
    return added == 1;
  }
  return fresh(cluster) && fresh(2 + (lba - 544 + count - 1) / 64);
}
extern "C" DRESULT disk_write(BYTE d, const BYTE *data, LBA_t pos, UINT n) {
  if (!enabled || failed || lost || aborting || disk_status(d) || !permitted(data, pos, n) ||
      aborting) {
    failed = true;
    say("WRITE refused");
    return RES_WRPRT;
  }
  ++writeCount;
  if (!finish(tuh_msc_write10(drive, 0, data, pos, n, complete, 0)) ||
      disk_read(0, compare, pos, n) || memcmp(data, compare, 512 * n)) {
    failed = true;
    return RES_ERROR;
  }
  ++readback;
  return RES_OK;
}
extern "C" DRESULT disk_ioctl(BYTE d, BYTE cmd, void *) {
  if (d || cmd != CTRL_SYNC || !enabled || writeCount != readback || !ready())
    return RES_ERROR;
  ++syncs;
  return RES_OK;
}
static bool verifyPart(const Part &p) {
  if (f_open(&file, p.path, FA_READ) != FR_OK)
    return false;
  bool ok = f_size(&file) == p.size;
  for (unsigned i = 0; ok && i < p.size; i += 4096) {
    unsigned n = std::min(p.size - i, 4096u);
    UINT got = 0;
    ok = !aborting && !f_read(&file, contents + i, n, &got) && got == n;
  }
  auto rc = f_close(&file);
  if (!ok || rc || memcmp(p.src, contents, p.size) || mmb1::crc32(contents, p.size) != p.crc)
    return false;
  say("REREAD size=%u crc=%08x equal=1", p.size, p.crc);
  return true;
}
static bool create(const Part &p) {
  if (aborting || failed || lost || f_open(&file, p.path, FA_CREATE_NEW | FA_WRITE) != FR_OK)
    return false;
  bool ok = true;
  for (unsigned i = 0; ok && i < p.size; i += 4096) {
    unsigned n = std::min(p.size - i, 4096u);
    UINT doneBytes = 0;
    ok = !aborting && !f_write(&file, p.src + i, n, &doneBytes) && n == doneBytes;
  }
  auto sync = f_sync(&file);
  auto close = f_close(&file);
  return ok && !sync && !close && !failed && writeCount == readback && verifyPart(p);
}
static bool authorize() {
  if (cfgCRC != 0xe6f42f3a || !inspect() || serialHash != 0x0f5357ea || vol != 0xb470241c ||
      sectors != 3915776 || fs.volbase != 32 || fs.fatbase != 34 || fs.fsize != 239 ||
      fs.dirbase != 512 || fs.database != 544 || fs.csize != 64 || fs.n_fatent != 61177 ||
      !mirrors() || freeClusters != 6320)
    return false;
  baseline = false;
  static FILINFO info{};
  if (f_stat("miniMIDI", &info) != FR_OK || info.fattrib != AM_DIR ||
      f_stat("miniMIDI/NIGHT8", &info) != FR_NO_FILE)
    return false;
  static DIR dir;
  if (f_opendir(&dir, "miniMIDI") != FR_OK)
    return false;
  parent = dir.obj.sclust;
  if (f_closedir(&dir) != FR_OK || parent < 2 || parent >= fs.n_fatent || fresh(parent))
    return false;
  for (const auto &p : parts)
    if (p.size > sizeof contents || mmb1::crc32(p.src, p.size) != p.crc)
      return false;
  return !aborting && ready() && ready();
}
static bool run() {
  bool ok = authorize();
  if (ok) {
    say("IDENTITY pass free=6320 destination_unused=1");
    enabled = true;
    ok = !aborting && f_mkdir("miniMIDI/NIGHT8") == FR_OK && added == 1 && !failed;
    for (const auto &p : parts) {
      if (!ok || aborting) {
        ok = false;
        break;
      }
      ok = create(p);
    }
    enabled = false;
  }
  f_mount(nullptr, "", 0);
  if (ok && !aborting && !failed && syncs >= 5 && writeCount == readback && ready() &&
      !f_mount(&fs, "", 1)) {
    say("REMOUNT protected=%u", unsigned(disk_status(0) == STA_PROTECT));
    for (const auto &p : parts)
      if (ok)
        ok = verifyPart(p);
    ok = ok && mirrors() && freeClusters == 6314 && ready();
  } else
    ok = false;
  f_mount(nullptr, "", 0);
  say("STAGE result=%u writes=%u verified=%u syncs=%u enabled=%u", ok, writeCount, readback, syncs,
      enabled);
  return ok;
}
