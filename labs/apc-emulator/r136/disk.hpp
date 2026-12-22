#pragma once
#include <r134/audio.hpp>
#include <r134/fatfs.hpp>
namespace disk {
#ifdef APC_R110
alignas(4) uint8_t night[11164];
#endif
FATFS fs;
r134::Fat files;
r134::FatWindow<4> window;
uint32_t desc[10], sectors, calls, worst, errors;
uint8_t drive;
bool online, pending, valid;
alignas(4) uint8_t packet[4608];
void service();
uint32_t crc(const void *p, unsigned n) { return ~samples::update(~0u, (const uint8_t *)p, n); }
bool complete(uint8_t a, const tuh_msc_complete_data_t *x) {
  if (!online || !pending || a != drive)
    return false;
  valid = x->scsi_data == packet && x->csw->signature == MSC_CSW_SIGNATURE &&
          x->cbw->tag == x->csw->tag && !x->csw->data_residue && !x->csw->status;
  pending = false;
  return true;
}
void fail() {
  online = pending = false;
  ++errors;
  window.clear();
  ++files.epoch;
}
DRESULT raw(BYTE d, BYTE *dst, LBA_t pos, UINT n) {
  if (d || !online || !n || n > 9 || pos >= 3915776 || n > 3915776 - pos || pending)
    return RES_ERROR;
  uint32_t t = time_us_32();
  pending = true;
  valid = false;
  if (!tuh_msc_read10(drive, 0, packet, pos, n, complete, 0))
    fail();
  while (pending) {
    service();
    if (time_us_32() - t > 250000)
      fail();
  }
  if (!valid || !online) {
    fail();
    return RES_ERROR;
  }
  worst = std::max(worst, time_us_32() - t);
  ++calls;
  sectors += n;
  memcpy(dst, packet, 512 * n);
  return RES_OK;
}
static uint8_t chunk[2048];
bool mount() {
  if (drive || !tuh_msc_mounted(1) || topology[7].vid != 0x2109 || topology[7].pid != 0x2822)
    return false;
  auto &x = topology[1];
  if (x.hub != 7 || x.port != 1 || x.vid != 0x8644 || x.pid != 0x800b || x.speed ||
      desc[1] != 0xe6f42f3a || tuh_msc_get_maxlun(1) != 1 || tuh_msc_get_block_size(1, 0) != 512 ||
      tuh_msc_get_block_count(1, 0) != 3915776)
    return false;
  static uint8_t serial[128];
  unsigned id = 2166136261u;
  if (tuh_descriptor_get_serial_string_sync(1, 0x409, serial, sizeof serial) != XFER_RESULT_SUCCESS ||
      serial[0] < 4 || serial[0] > sizeof serial || serial[1] != 3)
    return false;
  for (unsigned i = 2; i < serial[0]; i += 2)
    id = (id ^ serial[i]) * 16777619u;
  if (id != 0x0f5357ea)
    return false;
  drive = 1;
  online = true;
  if (f_mount(&fs, "", 1) != FR_OK || fs.fs_type != FS_FAT16 || fs.volbase != 32 ||
      fs.database != 544 || fs.csize != 64) {
    fail();
    return false;
  }
  window.bind(fs);
  auto &bytes=chunk;
  r134::Stamp stamp{};
  const char *path = "miniMIDI/NIGHT8/HALO.BIN";
  uint32_t c = ~0u;
  if (!r134::Fat::stat(&files, path, stamp) || stamp.size != 11164) {
    fail();
    return false;
  }
  for (unsigned i = 0; i < stamp.size; i += 2048) {
    unsigned n = std::min<unsigned>(2048, stamp.size - i);
    if (!r134::Fat::read(&files, path, i, bytes, n)) {
      fail();
      return false;
    }
#ifdef APC_R110
    memcpy(night+i,bytes,n);
#endif
    c = samples::update(c, bytes, n);
  }
  files.close();
  if (~c != 0x788c0307) {
    fail();
    return false;
  }
  return true;
}
} // namespace disk
extern "C" DSTATUS disk_status(BYTE d) { return !d && disk::online ? STA_PROTECT : STA_NOINIT; }
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
extern "C" DRESULT disk_read(BYTE d, BYTE *p, LBA_t l, UINT n) {
  return disk::window.read(d, p, l, n, disk::raw);
}
extern "C" DRESULT disk_ioctl(BYTE, BYTE, void *) { return RES_PARERR; }
extern "C" void tuh_msc_umount_cb(uint8_t a) {
  if (a == disk::drive)
    disk::fail();
}
