// One synthetic file. No caller-supplied write path or sample data.
#pragma once
#include "../r01/wave.hpp"
#include "ff.h"
#include <cstring>

namespace checkfile {
constexpr char path[] = "/PHCHECK.WAV";
constexpr unsigned size = 44 + 2 * r01::frames;
static unsigned char wave[size];

static void le(unsigned off, uint32_t v, unsigned bytes = 4) {
  for (unsigned i = 0; i < bytes; ++i)
    wave[off + i] = v >> (i * 8);
}
static void prepare() {
  memcpy(wave, "RIFF....WAVEfmt ", 16);
  le(4, size - 8);
  le(16, 16);
  le(20, 1, 2);
  le(22, 1, 2);
  le(24, r01::fs);
  le(28, r01::fs * 2);
  le(32, 2, 2);
  le(34, 16, 2);
  memcpy(wave + 36, "data", 4);
  le(40, size - 44);
  for (unsigned i = 0; i < r01::frames; i++)
    le(44 + i * 2, r01::sample(i, 60) / 256, 2);
}

static FRESULT create() {
  static FIL f;
  UINT n = 0;
  prepare();
  FRESULT r = f_open(&f, path, FA_CREATE_NEW | FA_WRITE);
  if (r != FR_OK)
    return r;
  r = f_write(&f, wave, size, &n);
  if (r == FR_OK && n != size)
    r = FR_DISK_ERR;
  if (r == FR_OK)
    r = f_sync(&f);
  FRESULT closed = f_close(&f);
  return r == FR_OK ? closed : r;
}
static FRESULT verify() {
  static FIL f;
  static uint8_t buf[512];
  prepare();
  FRESULT r = f_open(&f, path, FA_READ);
  if (r != FR_OK)
    return r;
  if (f_size(&f) != size)
    r = FR_INT_ERR;
  for (unsigned i = 0; r == FR_OK && i < size;) {
    UINT n = 0, len = size - i < sizeof buf ? size - i : sizeof buf;
    r = f_read(&f, buf, len, &n);
    if (r == FR_OK && (n != len || memcmp(buf, wave + i, n)))
      r = FR_INT_ERR;
    i += n;
  }
  FRESULT closed = f_close(&f);
  return r == FR_OK ? closed : r;
}
} // namespace checkfile
