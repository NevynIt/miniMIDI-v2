#pragma once
#include "common.hpp"
#include <cstdint>
#include <cstring>
#ifndef EMBED
#include "ff.h"
static FIL file;
#else
extern "C" const uint8_t bundle[];
#endif

// One local MIDI channel. Feed timestamped wire packets into the note table.
struct Midi {
  uint32_t due, events = 0, late = 0, worst = 0;
  volatile uint8_t velocity[128]{};
  void dispatch(const uint8_t *p) {
    if (p[0] == 0x90 || p[0] == 0x80)
      velocity[p[1]] = p[0] == 0x90 ? p[2] : 0;
  }
  void poll(uint32_t now) {
    while (int32_t(now - due) >= 0) {
      uint32_t lag = now - due;
      if (lag > worst)
        worst = lag;
      if (lag >= 1000)
        late++;
      uint8_t msg[] = {uint8_t(events & 1 ? 0x80 : 0x90),
                       uint8_t(48 + events / 2 % 24), 88};
      dispatch(msg);
      events++;
      due += 1000;
    }
  }
};
static Midi midi{};
static constexpr const char *names[] = {
    "miniMIDI/MANIFEST.TXT", "miniMIDI/START.HTM", "miniMIDI/APC.HTM",
    "miniMIDI/AFTER.MMS",    "miniMIDI/GLASS.TXT", "miniMIDI/QUIET.LUA"};
// Little endian records. Receiver stages the whole snapshot before exposing it.
static void frame(uint16_t n) { sendBytes((const uint8_t *)&n, 2); }
// Strict kit order. PC independently checks lengths, names and SHA-256.
static bool checksums(const uint8_t *p, unsigned n, unsigned *expected) {
  auto end = p + n;
  for (unsigned i = 1; i < 6; i++) {
    const char *name = names[i] + 9;
    while (*name) {
      if (p == end || *p++ != *name++)
        return false;
    }
    if (p == end || *p++ != ' ')
      return false;
    while (p < end && *p >= '0' && *p <= '9')
      p++;
    if (end - p < 75 || *p++ != ' ')
      return false;
    unsigned v = 0;
    for (int k = 0; k < 8; k++) {
      unsigned c = *p++;
      if (c >= '0' && c <= '9')
        c -= '0';
      else if (c >= 'a' && c <= 'f')
        c = c - 'a' + 10;
      else
        return false;
      v = v * 16 + c;
    }
    if (*p++ != ' ')
      return false;
    p += 64;
    if (*p++ != '\n')
      return false;
    expected[i] = v;
  }
  return p == end;
}
static bool serve() {
  unsigned expected[6]{}, index = 0;
#ifdef EMBED
  auto src = bundle;
#endif
  for (auto path : names) {
    unsigned size;
#ifdef EMBED
    (void)path;
    memcpy(&size, src, 4);
    src += 4;
#else
    if (f_open(&file, path, FA_READ) != FR_OK)
      return false;
    if (!f_size(&file) || f_size(&file) > 2 * 1024 * 1024) {
      f_close(&file);
      return false;
    }
    size = f_size(&file);
#endif
    unsigned sum = 0, original = size;
    while (size) {
      unsigned n = size > sizeof page ? sizeof page : size;
      poll();
#ifdef EMBED
      memcpy(page, src, n);
      src += n;
#else
      UINT got = 0;
      if (f_read(&file, page, n, &got) != FR_OK || got != n) {
        f_close(&file);
        return false;
      }
#endif
      poll();
      for (unsigned i = 0; i < n; i += 64) {
        sum = crc(sum, page + i, n - i > 64 ? 64 : n - i);
        poll();
      }
      frame(n);
      sendBytes(page, n);
      size -= n;
    }
#ifndef EMBED
    if (f_close(&file) != FR_OK)
      return false;
#endif
    if (index == 0) {
      if (original > sizeof page || !checksums(page, original, expected))
        return false;
    } else if (sum != expected[index])
      return false;
    index++;
    frame(0);
    sendBytes((const uint8_t *)&sum, 4);
  }
  return true;
}
static void fallback() {
  static const char html[] =
      "<!doctype html><title>miniMIDI</title><h1>Studio "
      "unavailable</h1><p>Check the USB drive. MIDI stays active.</p>";
  frame(65535);
  frame(sizeof html - 1);
  sendBytes((const uint8_t *)html, sizeof html - 1);
}
