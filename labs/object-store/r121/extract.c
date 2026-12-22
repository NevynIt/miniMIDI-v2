// Read the delivered FAT volumes via the firmware's read-only FatFs.
#include "ff.h"
#include "diskio.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !FF_FS_READONLY
#error Extraction requires a read-only build
#endif
static FILE *image;
DSTATUS disk_status(BYTE d) { return d ? STA_NOINIT : STA_PROTECT; }
DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
DRESULT disk_ioctl(BYTE d, BYTE command, void *p) { return RES_PARERR; }
DRESULT disk_read(BYTE d, BYTE *b, LBA_t lba, UINT count) {
  return d || fseek(image, 512L * lba, SEEK_SET) ||
                 fread(b, 512, count, image) != count
             ? RES_ERROR
             : RES_OK;
}
int main(int argc, char **argv) {
  assert(argc >= 4);
  image = fopen(argv[1], "rb");
  assert(image);
  FATFS fs;
  assert(f_mount(&fs, "", 1) == FR_OK);
  for (int i = 3; i < argc; ++i) {
    FIL f;
    char name[100];
    assert(strchr(argv[i], '/') == NULL && !strstr(argv[i], ".."));
    assert(snprintf(name, sizeof name, "%s%s", argv[2], argv[i]) < sizeof name);
    assert(f_open(&f, name, FA_READ) == FR_OK);
    FILE *out = fopen(argv[i], "wbx");
    assert(out);
    BYTE buf[8192];
    while (!f_eof(&f)) {
      UINT n = 0;
      assert(f_read(&f, buf, sizeof buf, &n) == FR_OK && n);
      assert(fwrite(buf, 1, n, out) == n);
    }
    printf("%s %lu\n", name, (unsigned long)f_size(&f));
    assert(!fclose(out) && f_close(&f) == FR_OK);
  }
  assert(f_mount(NULL, "", 0) == FR_OK && !fclose(image));
}
