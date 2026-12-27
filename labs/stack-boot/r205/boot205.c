#include "boot205.h"
static const char *states[] = {"RESET", "COMMISSION no profile",
                               "INVALID profile", "READY stopped", "RECOVERY"};
const char *b205_status(const b205 *b) { return states[b->state]; }
static const char *accept(b205 *b, const b205_profile *p) {
  if (p->magic != 0x4d4d3031 || p->version != FW_VERSION ||
      p->board != b->board || p->frames != FW_FRAMES || !p->plan ||
      p->plan > 255 || p->driver > 1) {
    if (b->state != B205_READY)
      b->state = B205_INVALID;
    return "INVALID profile";
  }
  b->plan = p->plan;
  b->driver = p->driver;
  b->state = B205_READY;
  return b205_status(b);
}
const char *b205_boot(b205 *b, b205_hal h, uint32_t board, int forced) {
  h.quiet(h.ctx);
  b->hal = h;
  b->board = board;
  b->state = B205_RESET;
  b->plan = b->driver = b->bad = b->used = 0;
  b->serial_up = !!h.serial(h.ctx);
  if (!b->serial_up || (board != B205_PICO && board != B205_PICO2)) {
    b->serial_up = 0;
    b->state = B205_RECOVERY;
    h.rom(h.ctx);
    return "RECOVERY ROM";
  }
  if (forced) {
    b->state = B205_RECOVERY;
    return "RECOVERY serial";
  }
  const b205_profile *p = h.resident(h.ctx);
  if (p)
    return accept(b, p);
  b->state = B205_COMMISSION;
  return b205_status(b);
}
static int same(const char *a, const char *b) {
  while (*a && *a == *b) {
    a++;
    b++;
  }
  return *a == *b;
}
static const char *command(b205 *b) {
  const char *s = b->buf;
  if (same(s, "status"))
    return b205_status(b);
  if (same(s, "url"))
    return "https://ai.dweomyr.it/minimidi/stack-boot/r205.html";
  if (same(s, "caps"))
    return b->board == B205_PICO
               ? "RP2040 SRAM=270336 PSRAM=0 UART=1 SD=0 v1 frames=32"
               : "RP2350 SRAM=532480 PSRAM=0 UART=1 SD=0 v1 frames=32";
  if (same(s, "recover")) {
    b->hal.quiet(b->hal.ctx);
    b->plan = b->driver = 0;
    b->state = B205_RECOVERY;
    return "RECOVERY serial";
  }
  if (same(s, "rom")) {
    b->hal.quiet(b->hal.ctx);
    b->state = B205_RECOVERY;
    b->plan = b->driver = b->serial_up = 0;
    b->hal.rom(b->hal.ctx);
    return "RECOVERY ROM";
  }
  if (same(s, "sd"))
    return "REFUSED no resident SD interface";
  // Volatile commissioning record: set V BOARD PLAN DRIVER
  if (s[0] == 's' && s[1] == 'e' && s[2] == 't' && s[3] == ' ') {
    s += 4;
    uint32_t v[4] = {0};
    for (unsigned i = 0; i < 4; i++) {
      if (*s < '0' || *s > '9')
        return "ERR syntax";
      while (*s >= '0' && *s <= '9') {
        v[i] = v[i] * 10 + (*s++ - '0');
        if (v[i] > 255)
          return "ERR range";
      }
      if (i < 3 && *s++ != ' ')
        return "ERR syntax";
    }
    if (*s)
      return "ERR syntax";
    const b205_profile p = {0x4d4d3031, v[0], v[1], FW_FRAMES, v[2], v[3]};
    return accept(b, &p);
  }
  return "ERR command";
}
const char *b205_byte(b205 *b, uint8_t c) {
  if (!b->serial_up)
    return 0;
  if (c == '\r' || c == '\n') {
    unsigned n = b->used, bad = b->bad;
    b->used = b->bad = 0;
    if (bad)
      return "ERR line";
    if (!n)
      return 0;
    b->buf[n] = 0;
    return command(b);
  }
  if (c < 32 || c > 126 || b->used >= B205_LINE - 1)
    b->bad = 1;
  else
    b->buf[b->used++] = (char)c;
  return 0;
}
