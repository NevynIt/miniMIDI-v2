#include "boot205.h"
static b205 device;
static unsigned sequence, mode;
static b205_profile record;
static void quiet(void *ctx) {
  (void)ctx;
  sequence = 10 * (sequence % 100000000) + 1;
}
static int serial(void *ctx) {
  (void)ctx;
  sequence = 10 * (sequence % 100000000) + 2;
  return mode != 4;
}
static const b205_profile *resident(void *ctx) {
  (void)ctx;
  sequence = 10 * (sequence % 100000000) + 3;
  return mode ? &record : 0;
}
static void rom(void *ctx) {
  (void)ctx;
  sequence = 10 * (sequence % 100000000) + 4;
}
const char *reset(unsigned board, unsigned scenario) {
  sequence = 0;
  mode = scenario;
  record = (b205_profile){scenario == 2 ? 0 : 0x4d4d3031, 1, board, 32, 7, 0};
  b205_hal h = {0, quiet, serial, resident, rom};
  return b205_boot(&device, h, board, scenario == 3);
}
const char *feed(unsigned c) { return b205_byte(&device, c); }
unsigned field(unsigned i) {
  switch (i) {
  case 0:
    return device.state;
  case 1:
    return device.plan;
  case 2:
    return device.driver;
  case 3:
    return sequence;
  default:
    return device.serial_up;
  }
}
#ifdef NATIVE
#include <stdio.h>
int main(void) {
  char line[256];
  unsigned board, scenario;
  while (fgets(line, sizeof line, stdin)) {
    const char *reply = 0;
    if (sscanf(line, "@%u %u", &board, &scenario) == 2)
      reply = reset(board, scenario);
    else
      for (char *p = line; *p; p++) {
        const char *s = feed((unsigned char)*p);
        if (s)
          reply = s;
      }
    printf("%s|%u,%u,%u,%u,%u\n", reply ? reply : "-", field(0), field(1),
           field(2), field(3), field(4));
  }
}
#endif
