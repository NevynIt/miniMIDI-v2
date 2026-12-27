#include "level.h"
int16_t window[32];
static const int16_t steps[32] = {-32768, 32767,  -8192, 8192,   -1,  1,
                                  16384,  -16384, 30000, -30000, 1234};
level251 fixture = {steps, steps, window, 512, 16, 0, 0};
const fw_block block = {{0, 48000, 32}, 0, 0};
unsigned replay(unsigned mode) {
  fixture.mode = mode;
  fixture.reduction = 0;
  return pb251(&fixture, &block);
}
