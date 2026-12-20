// Temporary RP2040 C SRAM reader. No local sound, SD, flash or MSC write path.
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

static void poll();
static void sendBytes(const uint8_t *, unsigned);
#include "service.hpp"

static uint32_t start, first, received, last, gap;
static bool measuring, transmit;
static unsigned reads;
static uint32_t trace[512];
static void traceRead(unsigned n, uint32_t us) {
  if (measuring && reads < 512)
    trace[reads++] = (n << 24) | us;
}
static void say(const char *fmt, ...) {
  if (measuring)
    return;
  char msg[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof msg, fmt, ap);
  va_end(ap);
  uart_puts(uart0, msg);
  uart_putc_raw(uart0, '\n');
}
static void pump() {
  auto now = time_us_32();
  if (measuring) {
    if (now - last > gap)
      gap = now - last;
    last = now;
    midi.poll(now);
  }
  watchdog_update();
  tuh_task_ext(0, false);
}
#define R34_TRACE
#include "bus.hpp"
static void poll() { pump(); }
static void sendBytes(const uint8_t *p, unsigned n) {
  if (!first && received > 450 && n == sizeof page)
    first = time_us_32() - start;
  received += n;
  if (transmit) {
    while (n--) {
      while (!uart_is_writable(uart0))
        poll();
      uart_putc_raw(uart0, *p++);
    }
  }
  poll();
}
static bool identify() {
  matched = false;
  inspect();
  return matched && !lost && fs.n_fats == 2 && fs.fatbase == 34 &&
         fs.fsize == 239 && fs.dirbase == 512 && fs.database == 544 &&
         fs.n_fatent == 61177 && drive == 1 && list[1].hub == 7;
}
static bool run(bool wire) {
  for (auto &v : midi.velocity)
    v = 0;
  midi.events = midi.worst = midi.late = 0;
  transmit = wire;
  first = received = gap = reads = 0;
  measuring = true;
  last = start = midi.due = time_us_32();
  bool pass = identify() && folder == FR_OK && serve();
  if (!pass)
    fallback();
  while (uart_get_hw(uart0)->fr & UART_UARTFR_BUSY_BITS)
    poll();
  pass = f_mount(nullptr, "", 0) == FR_OK && pass;
  poll();
  unsigned elapsed = time_us_32() - start;
  // Finish any pending note pair in memory. Report only events during service.
  auto count = midi.events, late = midi.late, worst = midi.worst;
  if (count & 1)
    while (midi.events == count)
      poll();
  measuring = false;
  unsigned active = 0;
  for (auto v : midi.velocity)
    active += v != 0;
  say("mode=%c first=%u total=%u bytes=%u reads=%u events=%u late=%u lag=%u "
      "gap=%u active=%u",
      wire ? 'S' : 'Q', first, elapsed, received, reads, count, late, worst,
      gap, active);
  return pass && !lost && !active && reads && reads < 512 &&
         tuh_msc_ready(drive);
}
int main() {
  timer_hw->dbgpause = 0;
  for (unsigned pin = yd::id0; pin <= yd::id1; pin++) {
    gpio_init(pin);
    gpio_pull_up(pin);
  }
  busy_wait_us_32(500);
  auto straps = gpio_get_all();
  busy_wait_us_32(500);
  if (yd::identify(straps, gpio_get_all()) != 1 ||
      memcmp(r19_uid, "5044187858B16B0C", 17)) {
    watchdog_reboot(0, 0, 20);
    for (;;)
      tight_loop_contents();
  }
  uart_init(uart0, 115200);
  gpio_pull_up(yd::uart_rx);
  gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
  gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
  watchdog_enable(7500, false);
  tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
  busy_wait_ms(100);
  auto boot = time_us_32();
  unsigned ready = 0;
  if (tusb_init(0, &host)) {
    while (time_us_32() - boot < 360000000) {
      pump();
      if (!ready && drive && tuh_msc_mounted(drive))
        ready = time_us_32() - boot;
      if (!uart_is_readable(uart0))
        continue;
      int cmd = uart_getc(uart0);
      if (cmd == 'X')
        break;
      if (cmd == '?') {
        say("clock=%u mount_us=%u", clock_get_hz(clk_sys), ready);
        bool pass = identify();
        f_mount(nullptr, "", 0);
        say(pass ? "ID PASS" : "ID FAIL");
      } else if (cmd == 'S' || cmd == 'Q') {
        say(run(cmd == 'S') ? "KIT PASS" : "KIT FAIL");
      } else if (cmd == 'T') {
        uart_write_blocking(uart0, (const uint8_t *)trace, reads * 4);
      }
    }
  }
  watchdog_reboot(0, 0, 20);
  for (;;)
    tight_loop_contents();
}
