#include "level.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
extern unsigned replay(unsigned);
extern int16_t window[32], *render(unsigned, unsigned, unsigned);
extern int32_t *history(void);
static int clip(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
static int mul(int x, int y) { return clip(floor(x * (double)y / 32768 + .5)); }
int main(void) {
  int16_t x[32], m[32], y[32];
  fw_block b = {{0, 48000, 32}, 0, 0};
  level251 s = {x, m, y, 512, 16, 0, 1};
  fw_pb pb = pb251;
  for (int k = 1; k <= 5; k++) {
    assert(replay(k) == 32);
    assert(fwrite(window, 2, 32, stdout) == 32);
    s.mode = k;
    for (int n = -32768; n < 32768; n += 32) {
      for (int j = 0; j < 32; j++) {
        x[j] = n + j;
        m[j] = j % 3 == 0 ? -32768 : j % 3 == 1 ? 0 : 32767;
      }
      assert(pb(&s, &b) == 32);
      for (int j = 0; j < 32; j++) {
        int v = x[j], c = m[j];
        if (k == 5) {
          assert(y[j] >= -20000 && y[j] <= 20000);
          continue;
        }
        int ref = k == 1   ? mul(v, (c + 32768) / 2)
                  : k == 2 ? mul(v, c)
                  : k == 3 ? mul(v, clip(v < 0 ? -v : v))
                           : clip(4 * v);
        assert(y[j] == ref);
      }
    }
    for (int j = 0; j < 32; j++)
      x[j] = 0;
    assert(pb(&s, &b) == 32);
    for (int j = 0; j < 32; j++)
      assert(!y[j]);
  }
  s.reduction = 0;
  for (int j = 0; j < 32; j++)
    x[j] = -32768;
  assert(pb(&s, &b) == 32 && s.reduction == 16384);
  for (int j = 0; j < 32; j++) {
    int v = -32768 + (j + 1) * 512;
    assert(y[j] == (v < -20000 ? -20000 : v));
  }
  for (int j = 0; j < 32; j++)
    x[j] = 8192;
  for (int n = 1; n <= 32; n++) {
    assert(pb(&s, &b) == 32 && s.reduction == 16384 - 512 * n);
    for (int j = 0; j < 32; j++)
      assert(y[j] == 4096 + 4 * ((n - 1) * 32 + j + 1));
  }
  s.attack = 0;
  assert(!pb(&s, &b));
  s.mode = 1;
  s.carrier = 0;
  assert(!pb(&s, &b));
  s.mode = 6;
  assert(!pb(&s, &b));
  for (unsigned k = 1; k <= 5; k++)
    for (unsigned d = 0; d < 2; d++) {
      int16_t *p = render(k, 100, d);
      assert(p && fwrite(p, 2, 96000, stdout) == 96000 &&
             fwrite(history(), 12, 3000, stdout) == 3000);
    }
}
