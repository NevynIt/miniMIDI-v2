// Exercise the same package decoder, scheduler, allocation and synthesis on Arm.
#include "dsp/rack.hpp"
#include "pico/stdlib.h"
#include <cstdio>
static const uint8_t bytes[] = {
#include "rack.inc"
};
int main() {
  stdio_init_all();
  dsp::Rack rack;
  if (!rack.loadPackage(bytes))
    return 1;
  using dsp::Event;
  Event chord[6];
  for (int n = 0; n < 6; n++)
    chord[n] = {0, Event::On, 1, 1, 48 + n * 4, 100};
  unsigned worst = 0;
  float peak = 0;
  for (int b = 0; b < 375; b++) {
    auto start = time_us_32();
    if (!rack.begin(64, nullptr, {chord, b ? 0u : 6u}) || !rack.run())
      return 2;
    for (int k = 0; k < 64; k++)
      peak = std::max(peak, std::abs(rack.output(0, k)));
    worst = std::max(worst, unsigned(time_us_32() - start));
  }
  printf("6 voices, 375 blocks, max %u us, peak %f\n", worst, double(peak));
  return peak > 0 ? 0 : 3;
}
