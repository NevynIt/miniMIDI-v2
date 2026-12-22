// Compiled in Reed137's card.c to retain its exact pin setup, reset and
// release paths. CRC7 now protects every command. CID and CSD stay private.
#include "ffconf.h"
#include "hardware/watchdog.h"
uint32_t sd_speed(void) { return speed; }
static uint16_t crc16(const uint8_t *p, unsigned n) {
  static const uint16_t nibble[] = {
      0,      0x1021, 0x2042, 0x3063, 0x4084, 0x50a5, 0x60c6, 0x70e7,
      0x8108, 0x9129, 0xa14a, 0xb16b, 0xc18c, 0xd1ad, 0xe1ce, 0xf1ef};
  uint16_t c = 0;
  while (n--) {
    c ^= (uint16_t)*p++ << 8;
    c = (c << 4) ^ nibble[c >> 12];
    c = (c << 4) ^ nibble[c >> 12];
  }
  return c;
}
static bool sd_register(unsigned op, uint8_t *out) {
  bool ok = false;
  if (ready && command(op, 0) == 0) {
    absolute_time_t until = make_timeout_time_ms(120);
    unsigned token;
    do {
      token = x(255);
    } while (token == 255 && !time_reached(until));
    if (token == 254) {
      spi_read_blocking(spi0, 255, out, 16);
      unsigned hi = x(255);
      ok = (hi * 256 + x(255)) == crc16(out, 16);
    }
  }
  release();
  return ok;
}
bool sd_id(uint8_t *cid, uint32_t *sectors) {
  uint8_t csd[16];
  if (!ready || !hc || !sd_register(10, cid) || !sd_register(9, csd) ||
      (csd[0] >> 6) != 1)
    return false;
  unsigned c = ((unsigned)(csd[7] & 63) << 16) | (csd[8] << 8) | csd[9];
  *sectors = (c + 1) * 1024;
  return *sectors != 0;
}
#if !FF_FS_READONLY
extern bool save_poll(void);
static bool wait_idle(void) {
  absolute_time_t end = make_timeout_time_ms(750);
  unsigned i = 0;
  while (x(255) != 255) {
    if (time_reached(end))
      return false;
    // Finish the in-flight block on cancellation, never queue another.
    if (!(++i & 63))
      save_poll();
  }
  return true;
}
bool sd_sync(void) {
  if (!ready)
    return false;
  gpio_put(CS, 0);
  bool ok = wait_idle();
  release();
  if (ok)
    ok = command(13, 0) == 0 && x(255) == 0;
  release();
  return ok;
}
bool sd_protect_commands(void) {
  bool ok = ready && hc && command(59, 1) == 0;
  release();
  return ok && sd_sync();
}
bool sd_program(uint32_t l, const uint8_t *src) {
  if (!ready || !hc)
    return false;
  uint16_t crc = crc16(src, 512);
  bool ok = command(24, l) == 0;
  if (ok) {
    x(255);
    x(254);
    spi_write_blocking(spi0, src, 512);
    x(crc >> 8);
    x(crc);
    unsigned response = x(255);
    ok = (response & 31) == 5;
    if (!wait_idle())
      ok = false;
  }
  release();
  return ok && sd_sync();
}
#endif
