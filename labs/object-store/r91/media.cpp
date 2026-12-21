// Laboratory block adapter only. Host accepts an already unlinked, disposable
// private file descriptor. Browser receives an isolated linear-memory copy.
#include "ff.h"

#include "diskio.h"
#include "restore.hpp"
#include <cstring>
#ifndef __EMSCRIPTEN__
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
constexpr unsigned bytes = 8 << 20, sectors = bytes / 512;
FATFS fs;
bool present, cut;
unsigned fault;
bool readAt(unsigned pos, void *dst, unsigned n);
#ifdef __EMSCRIPTEN__
uint8_t data[bytes];
extern "C" uint8_t *image() { return data; }
bool readAt(unsigned pos, void *dst, unsigned n) {
  memcpy(dst, data + pos, n);
  return true;
}
bool writeAt(unsigned pos, const void *src, unsigned n) {
  memcpy(data + pos, src, n);
  return true;
}
bool flush() { return true; }
#else
int fd = -1;
bool readAt(unsigned pos, void *dst, unsigned n) {
  return pread(fd, dst, n, pos) == ssize_t(n);
}
bool writeAt(unsigned pos, const void *src, unsigned n) {
  return pwrite(fd, src, n, pos) == ssize_t(n);
}
bool flush() { return fdatasync(fd) == 0; }
extern "C" bool media(int candidate) {
  struct stat s {};
  char label[11];
  fd = -1;
  if (fstat(candidate, &s) || !S_ISREG(s.st_mode) || s.st_nlink != 0 ||
      s.st_size != bytes || pread(candidate, label, sizeof label, 43) != 11 ||
      memcmp(label, "R65 PRIVATE", 11))
    return false;
  fd = candidate;
  return true;
}
#endif
} // namespace
unsigned writes, seal;
void inject(unsigned i) { fault = i; }
extern "C" DSTATUS disk_status(BYTE d) {
  return d || !present || cut ? STA_NOINIT : 0;
}
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
extern "C" DRESULT disk_ioctl(BYTE d, BYTE cmd, void *) {
  return !disk_status(d) && cmd == CTRL_SYNC && flush() ? RES_OK : RES_ERROR;
}
extern "C" DRESULT disk_read(BYTE d, BYTE *dst, LBA_t pos, UINT n) {
  return !disk_status(d) && pos < sectors && n && n <= sectors - pos &&
                 readAt(pos * 512, dst, n * 512)
             ? RES_OK
             : RES_ERROR;
}
extern "C" DRESULT disk_write(BYTE d, const BYTE *src, LBA_t pos, UINT n) {
  if (disk_status(d) || pos >= sectors || !n || n > sectors - pos)
    return RES_ERROR;
  for (; n; n--, pos++, src += 512) {
    ++writes;
    const bool marker = (!memcmp(src, "P651", 4) || !memcmp(src, "B651", 4)) &&
                        !memcmp(src + 504, "DONE", 4);
    if (marker)
      seal = writes;
    unsigned keep = 512;
    if (fault == 1 && !memcmp(src, "SQC1", 4)) {
      keep = 193;
      cut = true;
    }
    if (fault >= 2 && fault <= 4 && marker) {
      keep = (fault - 2) * 256;
      cut = true;
    }
    if (fault == 5 && pos >= 33 && pos < 65) {
      BYTE old[512];
      if (!readAt(pos * 512, old, 512))
        return RES_ERROR;
      if (memcmp(old, src, 512)) {
        keep = 0;
        cut = true;
      }
    }
    if (!writeAt(pos * 512, src, keep) || cut)
      return RES_ERROR;
  }
  return RES_OK;
}

const char *mountDisk(bool restart, bool inserted) {
  using namespace restore;
  invalidate();
  f_mount(nullptr, "", 0);
  present = inserted;
  cut = false;
  writes = seal = fault = 0;
  bool ok = inserted && f_mount(&fs, "", 1) == FR_OK;
  bool agree = ok;
  for (unsigned i = 1; i <= 32 && agree; ++i) {
    BYTE a[512], b[512];
    agree = readAt(i * 512, a, 512) && readAt((i + 32) * 512, b, 512) &&
            !memcmp(a, b, 512);
  }
  return mounted(ok ? 1 : 0, restart, agree);
}

// Simulate an outside change on the private copy, including *after* preview.
// Never executed by the target service.
const char *damage(unsigned kind) {
  using namespace restore;
  Saved s;
  if (!r65::session.writable || !r65::inspect(Snapshot, s))
    return "noSnapshot";
  char p[96], alt[96];
  path(p, s,
       kind == 2   ? "song.sqc"
       : kind == 3 ? "RIG.JSON"
                   : "Bells/Chime.wav");
  path(alt, s, "Bells/Chime.off");
  if (kind < 2)
    return f_rename(kind ? p : alt, kind ? alt : p) == FR_OK ? "ok" : "failed";
  FIL f;
  if (f_open(&f, p, FA_READ | FA_WRITE) != FR_OK)
    return "failed";
  BYTE b = 0;
  UINT n;
  bool ok =
      f_lseek(&f, 128) == FR_OK && f_read(&f, &b, 1, &n) == FR_OK && n == 1;
  b ^= 1;
  ok = ok && f_lseek(&f, 128) == FR_OK && f_write(&f, &b, 1, &n) == FR_OK &&
       n == 1;
  return f_close(&f) == FR_OK && ok ? "ok" : "failed";
}
