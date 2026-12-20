// Link study only. No installation or BOOTSEL path.
#include "pico/stdlib.h"
#include "yd_bench.hpp"
#include <cstring>
static void poll();
static void sendBytes(const uint8_t *, unsigned);
#include "service.hpp"
#ifndef EMBED
#include "tusb.h"
static void pump() {
  midi.poll(time_us_32());
  tuh_task_ext(0, false);
}
static void say(const char *, ...) {}
#include "bus.hpp"
#endif
static void poll() {
  midi.poll(time_us_32());
#ifndef EMBED
  pump();
#endif
}
static void sendBytes(const uint8_t *p, unsigned n) {
  while (n--) {
    while (!uart_is_writable(uart0))
      poll();
    uart_putc_raw(uart0, *p++);
  }
}
int main() {
  uart_init(uart0, 115200);
  gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
  gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
  midi.due = time_us_32();
#ifndef EMBED
  tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
  if (!tusb_init(0, &host))
    lost = true;
#endif
  for (;;) {
    poll();
    if (!uart_is_readable(uart0) || uart_getc(uart0) != 'S')
      continue;
#ifndef EMBED
    matched = false;
    inspect();
    if (!matched || folder != FR_OK || lost || !serve())
      fallback();
    f_mount(nullptr, "", 0);
#else
    if (!serve())
      fallback();
#endif
  }
}
