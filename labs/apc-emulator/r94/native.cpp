#include "engine.hpp"
#include <cstdio>

int main(int argc, char **argv) {
  if (argc != 2)
    return 1;
  FILE *pcm = fopen(argv[1], "wb");
  if (!pcm)
    return 2;
  char cmd;
  while (scanf(" %c", &cmd) == 1) {
    unsigned code = 0;
    if (cmd == 'R') {
      if (!startReed())
        return 3;
    } else if (cmd == 'B') {
      unsigned n;
      if (scanf("%u", &n) != 1)
        return 4;
      for (unsigned i = 0; i < n; ++i) {
        const auto *p = renderReed();
        if (!p || fwrite(p, sizeof(int16_t), 128, pcm) != 128)
          return 5;
      }
    } else if (cmd == 'E') {
      unsigned a[8];
      for (auto &v : a)
        if (scanf("%u", &v) != 1)
          return 6;
      code = perform(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    } else
      return 7;
    const auto &s = *readback();
    printf("%u", code);
    for (auto v : s.instrument)
      printf(" %u", v);
    for (auto &row : s.peer)
      for (auto v : row)
        printf(" %u", v);
    for (unsigned n = 0; n < 40; ++n)
      printf(" %u", led(n));
    for (unsigned n = 64; n < 67; ++n)
      printf(" %u", led(n));
    putchar('\n');
  }
  return fclose(pcm);
}
