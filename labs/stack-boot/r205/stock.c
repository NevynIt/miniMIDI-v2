#include "boot205.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include <stdio.h>
static void quiet(void *ctx) {
  (void)ctx;
} // cold stock board, no audio peripherals initialized
static int serial(void *ctx) {
  (void)ctx;
  return stdio_init_all();
}
static const b205_profile *resident(void *ctx) {
  (void)ctx;
  return 0;
}
static void rom(void *ctx) {
  (void)ctx;
  reset_usb_boot(0, 0);
}
int main(void) {
  b205 b;
  b205_hal h = {0, quiet, serial, resident, rom};
#if PICO_RP2040
  puts(b205_boot(&b, h, B205_PICO, 0));
#else
  puts(b205_boot(&b, h, B205_PICO2, 0));
#endif
  for (;;) {
    int c = getchar_timeout_us(1000);
    if (c >= 0) {
      const char *s = b205_byte(&b, c);
      if (s)
        puts(s);
    }
  }
}
