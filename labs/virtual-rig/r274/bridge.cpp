#include "loader.h"
#include "voice.hpp"
#include <stddef.h>
static_assert(sizeof(plan236) == 1140);
static plan236 image;
alignas(64) static mm_cell cells[32];
static int32_t trace[4][33];
extern "C" {
#ifdef __wasm__
void *memset(void *d, int v, size_t n) {
  while (n)
    ((unsigned char *)d)[--n] = v;
  return d;
}
#endif
plan236 *input() { return &image; }
int32_t *output() { return &trace[0][0]; }
// HOST236 validates and binds, but cannot execute Thumb instructions.
// Use the original Pulse implementation and perform port234's copy here.
int replay(unsigned cpu, unsigned base, unsigned route) {
  mm_arena arena;
  instance236 x = {};
  if (route > 1 || !mm_init(&arena, cells, 32) ||
      prepare236(&x, &image, &arena, base, cpu) != OK236 || !image.context)
    return 1;
  Voice213 voice;
  if (advance236(&x, INIT236))
    return 2;
  init213(&voice);
  if (advance236(&x, CONNECTED236) || advance236(&x, LIVE236))
    return 3;
  for (unsigned i = 0; i < 4; i++) {
    if (i == 2 && route236(&x, route))
      return 4;
    unsigned binding;
    __builtin_memcpy(&binding, x.ram + (image.section[9].address - base), 4);
    unsigned sink = i < 2 ? 0 : route;
    if (binding != image.section[7 + sink].address)
      return 5;
    fw_midi m = {(uint8_t)(i ? 128 : 144), 60, 90};
    fw_block b = {{32 * i, 48000, 32}, &m, 1 - i % 2};
    if (pulse213(&voice, &b) != 32)
      return 6;
    auto dest = x.ram + (binding - base);
    trace[i][0] = sink;
    for (unsigned j = 0; j < 32; j++) {
      __builtin_memcpy(dest + j * 4, voice.pcm + j, 4);
      __builtin_memcpy(&trace[i][j + 1], dest + j * 4, 4);
    }
  }
  stop213(&voice);
  if (advance236(&x, STOPPED236))
    return 7;
  for (unsigned i = 7; i <= 8; i++)
    for (unsigned j = 0; j < 128; j++)
      if (x.ram[image.section[i].address - base + j])
        return 8;
  return 0;
}
}
#ifndef __wasm__
#include <cstdio>
int main(int argc, char **argv) {
  if (argc != 2)
    return 1;
  FILE *f = fopen(argv[1], "rb");
  if (!f || fread(&image, sizeof image, 1, f) != 1)
    return 2;
  fclose(f);
  for (unsigned r = 0; r < 2; r++) {
    if (replay(image.cpu, image.base, r))
      return 3;
    for (auto &row : trace)
      for (auto v : row)
        printf("%d\n", v);
  }
}
#endif
