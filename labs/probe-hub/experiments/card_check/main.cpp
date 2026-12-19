// Temporary bench A only. No mass storage interface or general write command.
#include "hardware/clocks.h"
#include "hardware/spi.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "yd_bench.hpp"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <initializer_list>
namespace card {
static void poll() {}
} // namespace card
#include "../card_bus.hpp"
#include "files.hpp"

extern "C" DWORD get_fattime() {
  // Fixed date for the bench check. A has no wall clock.
  return (46u << 25) | (12u << 21) | (19u << 16);
}
namespace {
FATFS fs;
FIL file;
FILINFO info;
char line[1024], msg[1200];
uint8_t data[512];
uint32_t medium;
bool writable;

void output(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(msg, sizeof msg, fmt, ap);
  va_end(ap);
  uart_puts(uart0, n >= 0 && unsigned(n) < sizeof msg ? msg : "ERR length");
  uart_putc_raw(uart0, '\n');
}
uint32_t update(uint32_t crc, const void *bytes, unsigned n) {
  auto p = static_cast<const uint8_t *>(bytes);
  while (n--) {
    crc ^= *p++;
    for (int i = 0; i < 8; i++)
      crc = (crc >> 1) ^ ((0u - (crc & 1u)) & 0xedb88320u);
  }
  return crc;
}
bool reg(unsigned index, uint8_t *buf) {
  bool ok = !card::cmd(index) && card::wait(0xfe);
  if (ok) {
    spi_read_blocking(spi1, 255, buf, 16);
    unsigned crc = card::x() << 8;
    crc |= card::x();
    ok = (card::crc16(buf, 16) == crc);
  }
  card::drop();
  return ok;
}
unsigned status() {
  unsigned code = card::cmd(13) << 8;
  code |= card::x();
  card::drop();
  return code;
}
bool mount() {
  card::first_writable = UINT32_MAX;
  card::hz = 4000000;
  f_mount(nullptr, "0:", 0);
  FRESULT r = f_mount(&fs, "0:", 1);
  if (r != FR_OK) {
    output("ERR mount=%d cmd=%u status=%04x ocr=%08x lba=%u r=%02x "
           "crc=%04x/%04x sig=%04x type=%02x",
           r, card::failed, card::stat_r, card::ocr, card::address,
           card::response, card::sum, card::expected, card::signature,
           card::type);
    return false;
  }
  uint8_t cid[16], csd[16];
  if (!reg(10, cid) || !reg(9, csd) || (csd[0] >> 6) != 1) {
    output("ERR SD registers");
    return false;
  }
  medium = ~update(~0u, cid, 16);
  unsigned megabytes = (((csd[7] & 63u) << 16 | csd[8] << 8 | csd[9]) + 1) / 2;
  if (disk_read(0, data, fs.volbase, 1) != RES_OK) {
    output("ERR boot");
    return false;
  }
  unsigned flags = 0;
  if (fs.fs_type == FS_EXFAT)
    flags = data[106] & 6;
  if (fs.fs_type == FS_FAT32 || fs.fs_type == FS_FAT16) {
    if (disk_read(0, data, fs.fatbase, 1) != RES_OK) {
      output("ERR FAT");
      return false;
    }
    flags = fs.fs_type == FS_FAT32 ? (~data[7] & 12) : (~data[3] & 192);
  }
  unsigned stat = status();
  writable = !flags && !stat && !(csd[14] & 0x30);
  output("CARD tag=%08x MiB=%u stat=%04x wp=%u flags=%u fs=%u base=%lu "
         "cluster=%lu hz=%u",
         medium, megabytes, stat, (csd[14] & 0x30) >> 4, flags, fs.fs_type,
         (unsigned long)fs.volbase, (unsigned long)fs.csize * 512,
         card::clock_rate);
  return stat == 0;
}
FRESULT listing(const char *path, bool show, uint32_t &digest) {
  DIR dir;
  FRESULT r = f_opendir(&dir, path);
  if (r != FR_OK)
    return r;
  unsigned count = 0;
  uint32_t crc = ~0u;
  while ((r = f_readdir(&dir, &info)) == FR_OK && info.fname[0]) {
    if (++count > 8192) {
      r = FR_INT_ERR;
      break;
    }
    crc = update(crc, info.fname, strlen(info.fname) + 1);
    crc = update(crc, &info.fsize, sizeof info.fsize);
    crc = update(crc, &info.fattrib, 1);
    if (show)
      output("ITEM %02x %llu %s", info.fattrib, (unsigned long long)info.fsize,
             info.fname);
  }
  FRESULT closed = f_closedir(&dir);
  digest = ~crc;
  if (show && r == FR_OK && closed == FR_OK)
    output("DIR count=%u crc=%08x", count, digest);
  return r == FR_OK ? closed : r;
}
FRESULT readfile(const char *name, unsigned limit) {
  FRESULT r = f_open(&file, name, FA_READ);
  if (r != FR_OK)
    return r;
  unsigned got = 0;
  uint32_t crc = ~0u;
  while (got < limit && !f_eof(&file)) {
    UINT n = 0;
    r = f_read(&file, data, limit - got > 512 ? 512 : limit - got, &n);
    if (r != FR_OK || n == 0)
      break;
    crc = update(crc, data, n);
    got += n;
    static const char digits[] = "0123456789abcdef";
    static char encoded[1025];
    for (unsigned j = 0; j < n; j++) {
      encoded[2 * j] = digits[data[j] >> 4];
      encoded[2 * j + 1] = digits[data[j] & 15];
    }
    encoded[2 * n] = 0;
    output("DATA %s", encoded);
  }
  output("FILE size=%llu read=%u crc=%08x", (unsigned long long)f_size(&file),
         got, ~crc);
  FRESULT closed = f_close(&file);
  return r == FR_OK ? closed : r;
}

void request() {
  if (!strcmp(line, "who"))
    return output("CHECK " CHECK_BUILD " A");
  if (strcmp(line, "status") && strcmp(line, "verify") &&
      strncmp(line, "ls /", 4) && strncmp(line, "read ", 5) &&
      strncmp(line, "create ", 7))
    return output("ERR command");
  if (!mount())
    return;
  uint32_t digest = 0;
  FRESULT r = FR_OK;
  unsigned limit = 0;
  int pos = 0;
  if (!strcmp(line, "status")) {
    // Mount, media identity and read-only flags only.
  } else if (!strncmp(line, "ls /", 4))
    r = listing(line + 3, true, digest);
  else if (sscanf(line, "read %u %n", &limit, &pos) == 1 && pos > 0 &&
           line[pos] == '/' && limit <= 65536)
    r = readfile(line + pos, limit);
  else if (!strcmp(line, "verify"))
    r = checkfile::verify();
  else if (!strncmp(line, "create ", 7)) {
    r = listing("/", false, digest);
    char expected[64];
    snprintf(expected, sizeof expected, "create %08x %08x PHCHECK.WAV", medium,
             digest);
    if (r != FR_OK || strcmp(line, expected) || !writable)
      return output("ERR guard");
    if (f_stat(checkfile::path, &info) != FR_NO_FILE)
      return output("ERR path");
    FATFS *vol = nullptr;
    DWORD free_clusters = 0;
    r = f_getfree("0:", &free_clusters, &vol);
    if (r != FR_OK || !vol ||
        (uint64_t)free_clusters * vol->csize * 512 < checkfile::size + 512)
      return output("ERR space=%d", r);
    if (status())
      return output("ERR status");
    const auto id = medium;
    // Only this one FA_CREATE_NEW operation can reach disk_write.
    card::first_writable = fs.volbase + 1;
    r = checkfile::create();
    card::first_writable = UINT32_MAX;
    if (r != FR_OK || status())
      return output("ERR create=%d", r);
    output("CREATED PHCHECK.WAV bytes=%u", checkfile::size);
    if (!mount() || medium != id)
      return output("ERR remount");
    r = checkfile::verify();
  } else
    return output("ERR command");
  if (r != FR_OK)
    output("ERR fr=%d", r);
  else if (status())
    output("ERR card status");
  else
    output("OK");
}
} // namespace
int main() {
  set_sys_clock_khz(120000, true);
  char uid[17];
  pico_get_unique_board_id_string(uid, sizeof uid);
  for (auto pin : {yd::id0, yd::id1}) {
    gpio_init(pin);
    gpio_pull_up(pin);
  }
  busy_wait_ms(2);
  auto a = gpio_get_all();
  busy_wait_ms(2);
  if (yd::identify(a, gpio_get_all()) != 0 || strcmp(uid, "5044187888936B1C")) {
    while (true)
      tight_loop_contents();
  }
  gpio_pull_up(yd::uart_rx);
  uart_init(uart0, 115200);
  gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
  gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
  unsigned n = 0;
  while (true) {
    unsigned char c = uart_getc(uart0);
    if (c == '?') {
      // Reset a partial line even if the UART saw a spurious byte at boot.
      n = 0;
      output("YD role=A id=0 uid=%s", uid);
    } else if (c == '\n') {
      if (n && n < sizeof line) {
        line[n] = 0;
        request();
        f_mount(nullptr, "0:", 0);
        card::first_writable = UINT32_MAX;
      }
      n = 0;
    } else if (n < sizeof line) {
      if (c < 32 || c == 127)
        n = sizeof line;
      else
        line[n++] = c;
    }
  }
}
