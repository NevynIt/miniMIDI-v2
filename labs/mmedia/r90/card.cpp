// Memory-only FatFs backend adapted from Object Store R65 (45009875cc35).
// This module cannot open a host file, physical drive or USB device.
#include "ff.h"

// diskio.h requires the FatFs types above.
#include "diskio.h"
#include <cstring>

static constexpr unsigned sectors = 16384;
static BYTE media[512 * sectors], buffer[65536];
static char path[2][128];
static FATFS fs;
static unsigned reads, writes;
extern "C" {
DSTATUS disk_status(BYTE d) { return d ? STA_NOINIT : 0; }
DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
DRESULT disk_ioctl(BYTE d, BYTE command, void *) {
  return !d && command == CTRL_SYNC ? RES_OK : RES_ERROR;
}
DRESULT disk_read(BYTE d, BYTE *dest, LBA_t pos, UINT count) {
  if (d || pos >= sectors || !count || count > sectors - pos)
    return RES_ERROR;
  memcpy(dest, media + 512 * pos, 512 * count);
  reads += count;
  return RES_OK;
}
DRESULT disk_write(BYTE d, const BYTE *src, LBA_t pos, UINT count) {
  if (d || pos >= sectors || !count || count > sectors - pos)
    return RES_ERROR;
  memcpy(media + 512 * pos, src, 512 * count);
  writes += count;
  return RES_OK;
}
BYTE *image() { return media; }
BYTE *data() { return buffer; }
char *name(int i) { return path[i & 1]; }
unsigned count(int write) { return write ? writes : reads; }
int remount() {
  reads = writes = 0;
  f_mount(nullptr, "", 0);
  return f_mount(&fs, "", 1);
}
int folder() { return f_mkdir(path[0]); }
int move() { return f_rename(path[0], path[1]); }
int removeFile() { return f_unlink(path[0]); }
int transfer(int size) {
  FIL file;
  UINT n = 0;
  if (size > int(sizeof buffer))
    return -2;
  auto result =
      f_open(&file, path[0], size < 0 ? FA_READ : FA_WRITE | FA_CREATE_ALWAYS);
  if (result == FR_NO_FILE || result == FR_NO_PATH)
    return -1;
  if (result != FR_OK)
    return -2;
  if (size < 0) {
    size = f_size(&file);
    result = size > int(sizeof buffer) ? FR_INVALID_PARAMETER
                                       : f_read(&file, buffer, size, &n);
  } else
    result = f_write(&file, buffer, size, &n);
  return f_close(&file) == FR_OK && result == FR_OK && n == unsigned(size)
             ? size
             : -2;
}
}
