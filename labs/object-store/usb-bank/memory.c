// Host fixture generator. The only reachable "disk" is zero-filled process RAM.
// Never linked into the readers or the Arm study.
#include "ff.h"
#include "diskio.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { sectors = 131072 };
static BYTE image[sectors * 512], work[8192], scratch[65536];
DSTATUS disk_status(BYTE drive) { return drive ? STA_NOINIT : 0; }
DSTATUS disk_initialize(BYTE drive) { return disk_status(drive); }
DRESULT disk_ioctl(BYTE drive, BYTE cmd, void *v) {
  if (drive)
    return RES_PARERR;
  if (cmd == GET_SECTOR_COUNT)
    *(LBA_t *)v = sectors;
  else if (cmd == GET_BLOCK_SIZE)
    *(DWORD *)v = 1;
  else if (cmd != CTRL_SYNC)
    return RES_PARERR;
  return RES_OK;
}
DRESULT disk_read(BYTE drive, BYTE *p, LBA_t l, UINT n) {
  assert(!drive && l < sectors && n <= sectors - l);
  memcpy(p, image + 512 * l, 512 * n);
  return RES_OK;
}
DRESULT disk_write(BYTE drive, const BYTE *p, LBA_t l, UINT n) {
  assert(!drive && l < sectors && n <= sectors - l);
  memcpy(image + 512 * l, p, 512 * n);
  return RES_OK;
}
int main(int argc, char **argv) {
  assert(argc == 2);
  int ex = !strcmp(argv[1], "exfat");
  assert(ex || !strcmp(argv[1], "fat32"));
  MKFS_PARM opts = {.fmt = ex ? FM_EXFAT : FM_FAT32, .n_fat = 1, .au_size = ex ? 32768 : 512};
  FATFS fs;
  assert(f_mkfs("", &opts, work, sizeof work) == FR_OK);
  assert(f_mount(&fs, "", 1) == FR_OK && fs.fs_type == (ex ? FS_EXFAT : FS_FAT32));
  assert(f_mkdir("miniMIDI") == FR_OK && f_mkdir("miniMIDI/NIGHT8") == FR_OK);
  const char *names[] = {"BANK.BIN", "HALO.BIN", "LICENSE.TXT", "INDEX.TXT"};
  for (unsigned i = 0; i < 4; i++) {
    char path[80];
    snprintf(path, sizeof path, "miniMIDI/NIGHT8/%s", names[i]);
    FILE *input = fopen(path, "rb");
    assert(input);
    UINT n = fread(scratch, 1, sizeof scratch, input), written;
    assert(n && feof(input) && !ferror(input));
    fclose(input);
    FIL file;
    assert(f_open(&file, path, FA_CREATE_NEW | FA_WRITE) == FR_OK);
    assert(f_write(&file, scratch, n, &written) == FR_OK && written == n);
    assert(f_sync(&file) == FR_OK && f_close(&file) == FR_OK);
  }
  assert(f_mount(NULL, "", 0) == FR_OK);
  assert(fwrite(image, 1, sizeof image, stdout) == sizeof image);
}
