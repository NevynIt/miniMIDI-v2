// Compare every sample, all 128 MIDI lamp slots and every display byte.
#include <cassert>
#include <cstdint>
#include <cstdio>
extern "C" {
int startSet(int);
void inputSet(unsigned, unsigned, unsigned, unsigned, unsigned);
void cancelSet(unsigned);
const int16_t *audioSet(unsigned);
const int *readSet();
const uint8_t *ledSet();
const uint8_t *oledSet();
uint8_t *card();
}
static void emit(const void *src, size_t n) {
  assert(fwrite(src, 1, n, stdout) == n);
}
int main() {
  unsigned op, a, b, c, d, e;
  while (scanf("%u", &op) == 1) {
    switch (op) {
    case 0:
      assert(scanf("%u", &a) == 1 && startSet(a));
      break;
    case 1:
      assert(scanf("%u%u%u%u%u", &a, &b, &c, &d, &e) == 5);
      inputSet(a, b, c, d, e);
      break;
    case 2:
      assert(scanf("%u", &a) == 1 && a <= 32);
      emit(audioSet(a), a * 256);
      break;
    case 3:
      emit(readSet(), 64 * 4);
      emit(ledSet(), 128 * 3);
      emit(oledSet(), 1024);
      break;
    case 4:
      assert(scanf("%u", &a) == 1);
      cancelSet(a);
      break;
    case 5:
      assert(scanf("%u", &a) == 1 && a < (8 << 20));
      card()[a] ^= 1;
      break;
    default:
      return 1;
    }
  }
}
