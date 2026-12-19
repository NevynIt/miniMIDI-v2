// File operations against a sparse in-memory card only.
#include "ff.h"

#include "diskio.h"
#include "files.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <map>

static std::map<LBA_t, std::array<BYTE, 512>> sectors;
static unsigned writes;
extern "C" DSTATUS disk_status(BYTE d) { return d ? STA_NOINIT : 0; }
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
extern "C" DWORD get_fattime() {
  return (46u << 25) | (12u << 21) | (19u << 16);
}
extern "C" DRESULT disk_ioctl(BYTE, BYTE cmd, void *arg) {
  if (cmd == GET_SECTOR_COUNT)
    *static_cast<LBA_t *>(arg) = 1048576;
  else if (cmd == GET_BLOCK_SIZE)
    *static_cast<DWORD *>(arg) = 1;
  else if (cmd != CTRL_SYNC)
    return RES_PARERR;
  return RES_OK;
}
extern "C" DRESULT disk_read(BYTE, BYTE *buf, LBA_t n, UINT count) {
  for (UINT i = 0; i < count; i++)
    memcpy(buf + 512 * i, sectors[n + i].data(), 512);
  return RES_OK;
}
extern "C" DRESULT disk_write(BYTE, const BYTE *buf, LBA_t n, UINT count) {
  writes += count;
  for (UINT i = 0; i < count; i++)
    memcpy(sectors[n + i].data(), buf + 512 * i, 512);
  return RES_OK;
}
int main() {
  for (BYTE type : {FM_FAT32, FM_EXFAT}) {
    FATFS fs{};
    sectors.clear();
    MKFS_PARM opts{};
    opts.fmt = type;
    BYTE temp[4096];
    assert(f_mkfs("0:", &opts, temp, sizeof temp) == FR_OK);
    assert(f_mount(&fs, "0:", 1) == FR_OK);
    assert(fs.fs_type == (type == FM_FAT32 ? FS_FAT32 : FS_EXFAT));
    FIL f{};
    UINT n = 0;
    const char guide[] = "/Piano guide é.html";
    assert(f_open(&f, guide, FA_CREATE_NEW | FA_WRITE) == FR_OK);
    assert(f_write(&f, "demo", 4, &n) == FR_OK && n == 4 &&
           f_close(&f) == FR_OK);
    assert(checkfile::create() == FR_OK);
    assert(f_mount(nullptr, "0:", 0) == FR_OK &&
           f_mount(&fs, "0:", 1) == FR_OK);
    unsigned before = writes;
    assert(checkfile::verify() == FR_OK);
    assert(checkfile::create() == FR_EXIST && writes == before);
    assert(f_open(&f, guide, FA_READ) == FR_OK);
    assert(f_read(&f, temp, 4, &n) == FR_OK && n == 4 &&
           !memcmp(temp, "demo", 4));
    assert(f_close(&f) == FR_OK && f_mount(nullptr, "0:", 0) == FR_OK &&
           writes == before);
    printf("RAM %s create, remount, CRC-independent compare, collision and "
           "Unicode guide OK\n",
           type == FM_FAT32 ? "FAT32" : "exFAT");
  }
}
