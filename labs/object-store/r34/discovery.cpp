#include "hardware/clocks.h"
#include "hardware/structs/timer.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "tusb.h"
#include "yd_bench.hpp"
#include <cstdarg>
#include <cstdio>
#include <cstring>
extern "C" {
char __uninitialized_ram(r19_uid)[17];
}
static void say(const char *fmt, ...) {
  char msg[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof msg, fmt, ap);
  va_end(ap);
  uart_puts(uart0, msg);
  uart_putc_raw(uart0, '\n');
}
static void pump() { tuh_task_ext(0, false); }
#include "bus.hpp"
static void report() {
  for (int a = 1; a < 10; a++) {
    auto d = list[a];
    if (d.vid)
      say("%u/%u addr=%u %04x:%04x len=%u ma=%u msc+1=%u", d.hub, d.port, a,
          d.vid, d.pid, d.len, d.ma, d.msc);
  }
  inspect();
  say("END");
}
int main() {
  timer_hw->dbgpause = 0;
  for (unsigned pin = yd::id0; pin <= yd::id1; pin++) {
    gpio_init(pin);
    gpio_pull_up(pin);
  }
  busy_wait_us_32(500);
  auto first = gpio_get_all();
  busy_wait_us_32(500);
  if (yd::identify(first, gpio_get_all()) != 1 ||
      memcmp(r19_uid, "5044187858B16B0C", 17)) {
    watchdog_reboot(0, 0, 20);
    for (;;)
      tight_loop_contents();
  }
  uart_init(uart0, 115200);
  gpio_pull_up(yd::uart_rx);
  gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
  gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
  watchdog_enable(3500, false);
  tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
  busy_wait_ms(100);
  if (tusb_init(0, &host)) {
    auto boot = time_us_64();
    while (time_us_64() - boot < 35000000) {
      watchdog_update();
      pump();
      if (!uart_is_readable(uart0))
        continue;
      int c = uart_getc(uart0);
      if (c == 'X')
        break;
      if (c == '?')
        report();
    }
  }
  watchdog_reboot(0, 0, 20);
  for (;;)
    tight_loop_contents();
}
