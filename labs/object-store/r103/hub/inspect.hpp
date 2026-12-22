#pragma once
#include "ff.h"
#include "diskio.h"
static FATFS fs;
static FIL file;
static unsigned sectors, commands, reads, worst, freeClusters, serialHash, vol, writeCount;
#ifdef MODE_stage
static unsigned readback;
static uint8_t available[8192];
static bool baseline = true;
#endif
static bool done, good, enabled, failed;
alignas(4) static uint8_t tmp[8192], second[8192];
static bool complete(uint8_t a, const tuh_msc_complete_data_t *x) {
  good = a == drive && x->csw->signature == MSC_CSW_SIGNATURE && !x->csw->status &&
         !x->csw->data_residue && x->csw->tag == x->cbw->tag;
  done = true;
  return true;
}
static bool finish(bool queued) {
  auto start = ms();
  ++commands;
  while (queued && !lost && !done && ms() - start < 1800)
    pump();
  if (!queued || lost || !done || !good) {
    failed = true;
    say("IOERR queued=%u done=%u status=%u cmd=%u", queued, done, good, commands);
  }
  done = good = false;
  return !failed && !lost;
}
static bool ready() {
  return !lost && !failed && tuh_msc_ready(drive) &&
         finish(tuh_msc_test_unit_ready(drive, 0, complete, 0));
}
extern "C" DSTATUS disk_status(BYTE d) {
  if (d || !drive || failed || lost || !sectors || !tuh_msc_mounted(drive))
    return STA_NOINIT;
  return enabled ? 0 : STA_PROTECT;
}
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
extern "C" DRESULT disk_read(BYTE d, BYTE *data, LBA_t pos, UINT n) {
  if ((disk_status(d) & STA_NOINIT) || !n || pos >= sectors || n > sectors - pos)
    return RES_ERROR;
  while (n) {
    if (aborting && !enabled)
      return RES_ERROR;
    auto count = std::min(n, 16u);
    auto t = time_us_32();
    if (!finish(tuh_msc_read10(drive, 0, data, pos, count, complete, 0)))
      return RES_ERROR;
    ++reads;
    worst = std::max(worst, unsigned(time_us_32() - t));
    pos += count;
    n -= count;
    data += 512 * count;
  }
  return RES_OK;
}
static bool mirrors() {
  if (fs.fs_type != FS_FAT16 || fs.n_fats != 2 || fs.fsize > 1024 || fs.fsize * 256 < fs.n_fatent)
    return false;
  freeClusters = 0;
  for (unsigned i = 0; i < fs.fsize; i += 16) {
    unsigned n = std::min(16u, unsigned(fs.fsize - i));
    if (disk_read(0, tmp, fs.fatbase + i, n) ||
        disk_read(0, second, fs.fatbase + fs.fsize + i, n) || memcmp(tmp, second, n * 512))
      return false;
    if (!i) {
      say("FAT flags=%04x", mmb1::le16(tmp + 2));
      if (memcmp(tmp, "\xf8\xff\xff\xff", 4))
        return false;
    }
    for (unsigned j = 0; j < 256 * n && 256 * i + j < fs.n_fatent; j++)
      if (!mmb1::le16(tmp + 2 * j)) {
        ++freeClusters;
#ifdef MODE_stage
        if (baseline)
          available[(256 * i + j) / 8] |= 1u << (j % 8);
#endif
      }
  }
  say("FAT both_equal=1 free_clusters=%u free_KiB=%u", freeClusters,
      freeClusters * unsigned(fs.csize) / 2);
  return true;
}
static bool inspect() {
  sectors = tuh_msc_get_block_count(drive, 0);
  static uint8_t serial[128]{};
  tusb_desc_device_t d{};
  if (!tuh_descriptor_get_device_local(drive, &d))
    return false;
  if (d.iSerialNumber &&
      tuh_descriptor_get_serial_string_sync(drive, 0x409, serial, sizeof serial) ==
          XFER_RESULT_SUCCESS &&
      serial[0] > 2 && serial[0] <= sizeof serial && serial[1] == 3) {
    serialHash = 2166136261u;
    for (unsigned i = 2; i < serial[0]; i += 2)
      serialHash = (serialHash ^ serial[i]) * 16777619u;
  }
  say("ID rev=%04x sn_fingerprint=%08x", d.bcdDevice, serialHash);
  if (!ready() || !ready())
    return false;
  if (disk_read(0, tmp, 0, 1) || disk_read(0, second, 0, 1) || memcmp(tmp, second, 512))
    return false;
  say("LBA0 identical=1 sig=%04x partition=%02x", mmb1::le16(tmp + 510), tmp[450]);
  auto res = f_mount(&fs, "", 1);
  say("FS result=%u type=%u base=%u fat=%u len=%u fats=%u dir=%u data=%u csize=%u entries=%u", res,
      fs.fs_type, unsigned(fs.volbase), unsigned(fs.fatbase), unsigned(fs.fsize), fs.n_fats,
      unsigned(fs.dirbase), unsigned(fs.database), fs.csize, unsigned(fs.n_fatent));
  if (res)
    return false;
  DWORD vsn = 0;
  if (f_getlabel("", nullptr, &vsn))
    return false;
  vol = vsn;
  static FILINFO info{};
  auto a = f_stat("miniMIDI", &info);
  auto attr = info.fattrib;
  auto b = f_stat("miniMIDI/NIGHT8", &info);
  say("VOLUME fingerprint=%08x miniMIDI=%u attr=%02x NIGHT8=%u", vol, a, attr, b);
  return true;
}
#ifdef MODE_scan
static_assert(FF_FS_READONLY);
static constexpr char action[] = "scan";
extern "C" DRESULT disk_ioctl(BYTE, BYTE, void *) { return RES_PARERR; }
static DIR dirs[7];
static FILINFO info[7];
static char path[1024];
static unsigned files, dirsSeen, verified, attempts;
// Read only the first smpl extent. No filenames or sample data leave SRAM.
static unsigned pcmMatches;
static bool samplePage() {
  if (f_open(&file, path, FA_READ))
    return false;
  bool ok = false;
  for (uint64_t at = 12, limit = std::min<uint64_t>(f_size(&file), 1u << 24), count = 0;
       at + 12 <= limit && count < 16; count++) {
    UINT got = 0;
    if (f_lseek(&file, at) || f_tell(&file) != at || f_read(&file, tmp, 12, &got) || got != 12)
      break;
    uint64_t n = mmb1::le32(tmp + 4);
    if (at + 8 + n > f_size(&file))
      break;
    if (!memcmp(tmp, "LIST", 4) && !memcmp(tmp + 8, "sdta", 4) && n >= 2060) {
      if (f_read(&file, tmp, 8, &got) || got != 8 || memcmp(tmp, "smpl", 4) ||
          mmb1::le32(tmp + 4) < 2048 || mmb1::le32(tmp + 4) > n - 12)
        break;
      FSIZE_t base = f_tell(&file);
      FSIZE_t aligned = (base + 511) & ~FSIZE_t(511);
      if (aligned - base + 2048 > mmb1::le32(tmp + 4))
        aligned = base;
      unsigned dt[2]{};
      for (unsigned pass = 0; pass < 2; pass++) {
        if (f_lseek(&file, aligned) || f_tell(&file) != aligned)
          break;
        auto t = time_us_32();
        if (f_read(&file, pass ? second : tmp, 2048, &got) || got != 2048)
          break;
        dt[pass] = time_us_32() - t;
        if (pass)
          ok = !memcmp(tmp, second, 2048);
      }
      say("SF2 smpl=2048 same=%u us=%u,%u", ok, dt[0], dt[1]);
      break;
    }
    at += 8 + n + (n & 1);
  }
  return f_close(&file) == FR_OK && ok;
}
static bool walk(unsigned depth, unsigned len) {
  if (depth >= 7 || dirsSeen >= 72 || files >= 2048 || verified >= 3 || attempts >= 6 ||
      ms() - started > 30000)
    return true;
  auto &dir = dirs[depth];
  auto &f = info[depth];
  ++dirsSeen;
  if (f_opendir(&dir, path))
    return false;
  bool ok = true;
  while (!lost && !failed && !aborting && files < 2048 && verified < 3 && attempts < 6 &&
         ms() - started < 30000) {
    auto res = f_readdir(&dir, &f);
    if (res) {
      ok = false;
      break;
    }
    if (!f.fname[0])
      break;
    if (f.fname[0] == '.' || (f.fattrib & (AM_HID | AM_SYS)) ||
        len + strlen(f.fname) + 2 >= sizeof path)
      continue;
    if (strpbrk(f.fname, "/:\\"))
      continue;
    strcpy(path + len, f.fname);
    if (f.fattrib & AM_DIR) {
      unsigned end = strlen(path);
      path[end] = '/';
      path[end + 1] = 0;
      ok = walk(depth + 1, end + 1);
    } else {
      ++files;
      auto dot = strrchr(f.fname, '.');
      if (dot &&
          (!strcasecmp(dot, ".wav") || !strcasecmp(dot, ".sf2") || !strcasecmp(dot, ".flac") ||
           !strcasecmp(dot, ".aif") || !strcasecmp(dot, ".aiff")) &&
          f.fsize >= 2048) {
        ++attempts;
        bool same = true;
        for (unsigned pass = 0; pass < 2 && same; pass++) {
          UINT got = 0;
          if (f_open(&file, path, FA_READ)) {
            same = false;
            break;
          }
          auto t = time_us_32();
          auto ec = f_read(&file, pass ? second : tmp, 2048, &got);
          auto dt = time_us_32() - t;
          same = f_close(&file) == FR_OK && !ec && got == 2048;
          say("SAMPLE attempt=%u pass=%u bytes=%u us=%u", attempts, pass, got, unsigned(dt));
        }
        if (same && !memcmp(tmp, second, 2048)) {
          auto s = !memcmp(tmp, "RIFF", 4) && !memcmp(tmp + 8, "WAVE", 4)   ? "WAV"
                   : !memcmp(tmp, "RIFF", 4) && !memcmp(tmp + 8, "sfbk", 4) ? "SF2"
                   : !memcmp(tmp, "fLaC", 4)                                ? "FLAC"
                   : !memcmp(tmp, "FORM", 4)                                ? "AIFF"
                                                                            : nullptr;
          if (s) {
            ++verified;
            say("MATCH format=%s reread=1", s);
            if (!strcmp(s, "SF2") && samplePage())
              ++pcmMatches;
          }
        }
      }
    }
    path[len] = 0;
    if (!ok)
      break;
  }
  return !f_closedir(&dir) && ok && !failed && !aborting;
}
static bool run() {
  bool ok = inspect();
  if (ok) {
    bool visited = walk(0, 0);
    say("WALK success=%u matches=%u smpl=%u reads=%u worst_us=%u", visited, verified, pcmMatches,
        reads, worst);
    ok = visited && mirrors();
  }
  f_mount(nullptr, "", 0);
  say("DONE reads=%u max_us=%u writes=%u", reads, worst, writeCount);
  return ok;
}
#else
#include "stage.hpp"
#endif
