#pragma once
#include "pico/bootrom.h"
namespace resident {
#ifdef MM_NATIVE_ONLY
constexpr char identity[] = "MMHW2 rp2040-usb ";
#else
constexpr char identity[] = "MMHW2 rp2040-pizero ";
#endif
inline u32 expected, received, last;
inline bool prepared;
inline char line[576];
inline unsigned length;
inline void reply(const char *text) {
  tud_cdc_write_str(text);
  tud_cdc_write_str("\n");
  tud_cdc_write_flush();
}
inline void activate(bool valid) {
  expected = received = 0;
  if (!valid) {
#ifdef MM_CARD
    media::clear();
#endif
    ports::roles = 0;
    bridge::mode = bridge::off;
    setState(Idle);
    return;
  }
  // The keyboard may already have enumerated while no rack was loaded.
  for (auto &p : ports::list)
    for (auto &role : p.role)
      role = ports::muted;
  for (auto &p : ports::list)
    if (p.rx)
      ports::assign(p);
  resetInput();
  setState(Playing);
}
inline void boot() { activate(openRack()); }
inline int digit(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return 10 + c - 'a';
  return -1;
}
#ifdef MM_CARD
#include "card-browser.hpp"
#endif
inline bool number(const char *&s, u32 &v) {
  v = 0;
  unsigned n = 0;
  for (; *s && *s != ' '; ++s) {
    int d = digit(*s);
    if (d < 0 || ++n > 8)
      return false;
    v = v * 16 + d;
  }
  return n;
}
inline void poll(bool online) {
  if (!online) {
    length = 0;
#ifdef MM_CARD
    catalog::stop();
#endif
  }
  if (expected && runState() == Idle &&
      (!online || time_us_32() - last > 12000000))
    boot();
}
inline void command(const char *s) {
  if (!strcmp(s, "id")) {
    tud_cdc_write_str(identity);
    return reply(runState() == Playing ? "rack" : "idle");
  }
  if (!strcmp(s, "bootsel")) {
    reply("OK");
    for (auto t = time_us_32(); time_us_32() - t < 75000;)
      tud_task_ext(0, false);
    reset_usb_boot(0, 0);
  }
  u32 n;
  if (!strncmp(s, "rack ", 5)) {
    s += 5;
    if (!number(s, n) || *s || n < 216 || n > sizeof arena)
      return reply("ERR length");
#ifdef MM_CARD
    catalog::stop();
#endif
    if (runState() == Playing)
      setState(Parking);
    prepared = false;
    expected = n;
    received = 0;
    last = time_us_32();
    return reply("OK");
  }
  if (expected) {
    if (runState() != Idle)
      return reply("WAIT");
    last = time_us_32();
    if (!strcmp(s, "ready")) {
      prepared = true;
#ifdef MM_CARD
      media::clear();
#endif
      return reply("OK");
    }
    if (!strcmp(s, "cancel")) {
      boot();
      return reply("OK");
    }
    if (!prepared)
      return reply("ERR not ready");
    if (!strncmp(s, "data ", 5)) {
      s += 5;
      if (!number(s, n) || n != received || *s != ' ')
        return reply("ERR offset");
      ++s;
      unsigned size = strlen(s);
      if (!size || size > 512 || size % 2 || size / 2 > expected - received)
        return reply("ERR data");
      for (unsigned i = 0; i < size; i += 2) {
        int a = digit(s[i]), b = digit(s[i + 1]);
        if (a < 0 || b < 0)
          return reply("ERR digit");
        arena[received + i / 2] = (a << 4) | b;
      }
      received += size / 2;
      return reply("OK");
    }
    if (!strncmp(s, "commit ", 7)) {
      s += 7;
      if (!number(s, n) || *s || received != expected ||
          n != ~crc(~0u, arena, expected))
        return reply("ERR checksum");
      if (!loadRack(arena, expected)) {
        boot();
        return reply("ERR invalid rack or memory plan");
      }
      activate(true);
      return reply("OK");
    }
    return reply("ERR upload in progress");
  }
#ifndef MM_NATIVE_ONLY
#ifdef MM_CARD
  if (!strncmp(s, "dir ", 4))
    return catalog::open(s + 4);
  if (!strcmp(s, "next"))
    return catalog::next();
  if (!strcmp(s, "media")) {
    char replyText[] = "MEDIA 0";
    replyText[6] = "0123456789abcdef"[media::errors & 15];
    return reply(replyText);
  }
#endif
  if (!strcmp(s, "scan") || !strcmp(s, "check")) {
    for (; *s; s++)
      check::input(*s);
    return check::input('\n');
  }
#endif
  reply("ERR unsupported");
}
inline void input(int v) {
  if (v == '\n') {
    if (length < sizeof line) {
      line[length] = 0;
      command(line);
    } else
      reply("ERR line");
    length = 0;
  } else if (v != '\r' && length < sizeof line) {
    if (v < 32 || v > 126)
      length = sizeof line;
    else
      line[length++] = v;
  }
}
} // namespace resident
