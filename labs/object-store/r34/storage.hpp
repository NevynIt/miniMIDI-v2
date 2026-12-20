#include "ff.h"

#include "diskio.h"
static bool matched;
static unsigned folder;
static_assert(FF_FS_READONLY && !FF_USE_MKFS);
static FATFS fs;
static unsigned sectors;
static bool done, ok;
static bool complete(uint8_t a, const tuh_msc_complete_data_t *x) {
  ok = a == drive && x->csw->status == 0 && !x->csw->data_residue &&
       x->csw->tag == x->cbw->tag;
  done = true;
  return true;
}
static bool finish(bool queued) {
  auto t = time_us_32();
  while (queued && !lost && !done && time_us_32() - t < 1500000)
    pump();
  if (!queued || lost || !done || !ok)
    lost = true;
  done = false;
  return !lost;
}
extern "C" DSTATUS disk_status(BYTE d) {
  return !d && drive && !lost && sectors && tuh_msc_mounted(drive) ? 0
                                                                   : STA_NOINIT;
}
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
extern "C" DRESULT disk_read(BYTE d, BYTE *p, LBA_t pos, UINT n) {
  if (disk_status(d) || pos >= sectors || !n || n > sectors - pos || n > 64)
    return RES_ERROR;
#ifdef R34_TRACE
  auto start = time_us_32();
#endif
  bool success = finish(tuh_msc_read10(drive, 0, p, pos, n, complete, 0));
#ifdef R34_TRACE
  traceRead(n, time_us_32() - start);
#endif
  return success ? RES_OK : RES_ERROR;
}
extern "C" DRESULT disk_ioctl(BYTE, BYTE, void *) { return RES_PARERR; }
bool text(uint8_t id, char *s) {
  uint8_t b[64]{};
  if (tuh_descriptor_get_string_sync(drive, id, 0x409, b, sizeof b) !=
          XFER_RESULT_SUCCESS ||
      b[1] != 3 || b[0] < 4 || b[0] > sizeof b || b[0] % 2)
    return false;
  for (unsigned i = 2; i < b[0]; i += 2) {
    if (b[i + 1] || b[i] < 32 || b[i] > 126)
      return false;
    *s++ = b[i];
  }
  *s = 0;
  return true;
}
static unsigned hash(const char *s) {
  unsigned h = 2166136261;
  while (*s)
    h = (h ^ *s++) * 16777619;
  return h;
}
static void inspect() {
  if (!drive || lost || !tuh_msc_mounted(drive)) {
    say("absent");
    return;
  }
  tusb_desc_device_t d{};
  char sn[32]{}, product[32]{};
  if (!tuh_descriptor_get_device_local(drive, &d))
    return;
  if (!d.iSerialNumber || !text(d.iSerialNumber, sn))
    return;
  if (d.iProduct)
    text(d.iProduct, product);
  unsigned count = tuh_msc_get_block_count(drive, 0),
           size = tuh_msc_get_block_size(drive, 0),
           luns = tuh_msc_get_maxlun(drive);
  say("product=%s rev=%x serial_hash=%08x luns=%u sectors=%u bytes=%u", product,
      d.bcdDevice, hash(sn), luns, count, size);
  if (luns != 1 || size != 512 || !count)
    return;
  sectors = count;
  unsigned e = f_mount(&fs, "", 1);
  say("mount=%u type=%u start=%u cluster=%u", e, fs.fs_type, fs.volbase,
      fs.csize);
  if (e)
    return;
  DWORD id = 0;
  char label[64]{};
  if (f_getlabel("", label, &id))
    return;
  FILINFO fi{};
  unsigned exists = f_stat("miniMIDI", &fi);
  say("vol=%08x label_hash=%08x stat=%u", unsigned(id), hash(label), exists);
  folder = exists;
  matched = !lost && d.bcdDevice == 0x100 && hash(sn) == 0xf5357ea &&
            count == 3915776 && fs.fs_type == FS_FAT16 && fs.volbase == 32 &&
            fs.csize == 64 && id == 0xb470241c && !label[0];
}
