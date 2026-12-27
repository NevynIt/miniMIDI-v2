#define _POSIX_C_SOURCE 200809L
#include "mix.h"
#include <stdio.h>
#include <time.h>
static uint64_t ns(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}
int main(void) {
  mm_cell cells[20];
  p03_mix m = {.inputs = 16, .outputs = 4};
  fw_block b = {{0, 48000, 32}, 0, 0};
  for (unsigned i = 0; i < 16; i++) {
    m.input[i] = cells[i].pcm;
    for (unsigned j = 0; j < 32; j++)
      cells[i].pcm[j] = (int16_t)(j * 1800 - 28000);
  }
  for (unsigned o = 0; o < 4; o++)
    m.output[o] = cells[16 + o].pcm;
  uint64_t sum = 0, worst = 0;
  for (unsigned n = 0; n < 21; n++) {
    uint64_t start = ns();
    for (unsigned block = 0; block < 5000; block++) {
      for (unsigned o = 0; o < 4; o++)
        for (unsigned i = 0; i < 16; i++)
          m.target[o][i] = ((block + o) & 1 ? 1 : -1) * (int)(16000 + i * 900);
      if (p03_pb(&m, &b))
        return 1;
      b.clock.first += 32;
    }
    uint64_t elapsed = ns() - start;
    if (n) {
      sum += elapsed;
      if (elapsed > worst)
        worst = elapsed;
    }
  }
  printf("16x4 mean %.3f us/block, slowest batch mean %.3f us/block (20 x 5000 "
         "after warmup)\n",
         sum / 1e8, worst / 5e6);
}
