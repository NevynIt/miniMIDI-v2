#include "dsp/vm.hpp"
#include "pico/stdlib.h"
#include <memory>
#include <cstdio>
static const uint8_t bytes[] = {
#include "program.inc"
};
int main() {
  stdio_init_all();
  auto result = dsp::load(bytes, sizeof(bytes));
  if (!result)
    return 1;
  auto vm = std::make_unique<dsp::VM>(std::move(result.program));
  float left[128], right[128];
  float *outs[] = {left, right};
  uint32_t worst = 0;
  float peak = 0;
  for (unsigned n = 0; n < 375; n++) {
    uint32_t start = time_us_32();
    if (!vm->process(nullptr, outs, 128, n % 125 ? dsp::Hook::Count : dsp::Hook::Attack))
      return 2;
    worst = std::max(worst, uint32_t(time_us_32() - start));
    for (float v : left)
      peak = std::max(peak, std::abs(v));
  }
  printf("Worst of 375 blocks %lu us, peak %f\n", (unsigned long)worst, peak);
  return peak > 0 ? 0 : 3;
}
