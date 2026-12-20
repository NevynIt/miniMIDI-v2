// Fixed sequence. No formatting, removal, arbitrary path or raw command.
struct Piece {
  const char *path;
  unsigned offset, size, crc, version;
};
static constexpr Piece kit[] = {
#include "plan.hpp"
};
extern "C" {
alignas(4) uint8_t stage[98304];
}
static constexpr unsigned total = sizeof(kit) / sizeof(*kit);
static unsigned next, writes, readsBack;
static bool enabled, armed, allowed, failed;
static uint8_t verify[8192];
static bool ready() {
  return !lost && drive == 1 && tuh_msc_ready(drive) &&
         finish(tuh_msc_test_unit_ready(drive, 0, complete, 0));
}
extern "C" DRESULT disk_write(BYTE d, const BYTE *p, LBA_t pos, UINT n) {
  if (!enabled || !allowed || failed || !matched || d || drive != 1 ||
      disk_status(0) || pos < 34 || pos >= sectors || !n || n > 16 ||
      n > sectors - pos || !tuh_msc_ready(drive)) {
    failed = true;
    return RES_WRPRT;
  }
  writes++;
  if (!finish(tuh_msc_write10(drive, 0, p, pos, n, complete, 0)) ||
      disk_read(0, verify, pos, n) != RES_OK || memcmp(verify, p, n * 512)) {
    lost = true;
    failed = true;
    return RES_ERROR;
  }
  readsBack++;
  return RES_OK;
}
extern "C" DRESULT disk_ioctl(BYTE d, BYTE cmd, void *) {
  return !d && cmd == CTRL_SYNC && enabled && writes == readsBack && ready()
             ? RES_OK
             : RES_ERROR;
}
static bool mirrors() {
  static uint8_t other[8192];
  unsigned free = 0;
  for (unsigned i = 0; i < fs.fsize; i += 16) {
    auto n = (fs.fsize - i > 16) ? 16 : fs.fsize - i;
    if (disk_read(0, verify, fs.fatbase + i, n) ||
        disk_read(0, other, fs.fatbase + fs.fsize + i, n) ||
        memcmp(verify, other, n * 512))
      return false;
    if (!i && memcmp(verify, "\xf8\xff\xff\xff", 4))
      return false;
    for (unsigned j = 0; j < n * 256 && i * 256 + j < fs.n_fatent; j++)
      if (!(verify[2 * j] | verify[2 * j + 1]))
        free++;
  }
  say("FATs agree free=%u", free);
  return free == (next ? 45979u : 46009u);
}
static bool authorize() {
  // Require successful v1 service before the second load, in the same session.
  return next < total && (next == 0 || (next == 13 && served)) && identify() &&
         folder == (next ? FR_OK : FR_NO_FILE) && mirrors() && ready() &&
         ready();
}
static bool one() {
  auto &k = kit[next];
  if (!next && f_mkdir("miniMIDI") != FR_OK)
    return false;
  auto code =
      f_open(&file, k.path,
             FA_WRITE | ((!k.offset && k.version == 1) ? FA_CREATE_NEW
                                                       : FA_OPEN_EXISTING));
  if (code != FR_OK) {
    say("open %u", code);
    return false;
  }
  bool pass =
      f_size(&file) ==
          (k.version == 1 ? k.offset : (next == total - 1 ? 445 : 755114)) &&
      f_lseek(&file, k.offset) == FR_OK;
  for (unsigned i = 0; pass && i < k.size;) {
    unsigned n = k.size - i > 8192 ? 8192 : k.size - i;
    UINT wrote = 0;
    pass = f_write(&file, stage + i, n, &wrote) == FR_OK && wrote == n;
    i += n;
  }
  auto sync = f_sync(&file);
  auto close = f_close(&file);
  say("file=%u sync=%u close=%u writes=%u verified=%u", pass, sync, close,
      writes, readsBack);
  return pass && sync == FR_OK && close == FR_OK && !lost && !failed &&
         writes == readsBack;
}
static void action(int cmd) {
  bool valid = false;
  if (!failed && cmd == 'V') {
    valid = authorize();
    f_mount(nullptr, "", 0);
    armed = valid;
  } else if (!failed && cmd == 'W' && armed && next < total) {
    auto &k = kit[next];
    if (crc(0, stage, k.size) == k.crc && identify() &&
        folder == (next ? FR_OK : FR_NO_FILE) && ready()) {
      allowed = enabled = true;
      valid = one();
      allowed = enabled = false;
      if (valid) {
        ++next;
        if (next == 13 || next == total) {
          armed = false;
          valid = mirrors() && ready();
        }
      }
    }
    f_mount(nullptr, "", 0);
  } else if (!failed && cmd == 'U') {
    valid = next == total && !armed && !enabled && identify() &&
            folder == FR_OK && mirrors() && ready();
    f_mount(nullptr, "", 0);
  }
  failed = !valid;
  if (valid)
    say("%c PASS %u", cmd, next);
  else
    say("index %u lost %u FAIL", next, lost);
}
