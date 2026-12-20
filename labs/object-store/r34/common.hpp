#pragma once
#include <cstdint>
static uint8_t page[2048];

static uint32_t crc(uint32_t c, const uint8_t *p, unsigned n) {
  c = ~c;
  while (n--) {
    c ^= *p++;
    for (int i = 0; i < 8; i++)
      c = (c >> 1) ^ ((0 - (c & 1)) & 0xedb88320u);
  }
  return ~c;
}
