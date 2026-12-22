// Feed a deterministic SPI bus and simulated time to the production reader.
#include "reader.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { spi0, GPIO_OUT, GPIO_FUNC_SPI };
typedef unsigned absolute_time_t;
static unsigned ms, scenario, pos, op;
static bool selected;
static void sleep_ms(unsigned delay) { ms += delay; }
static unsigned make_timeout_time_ms(unsigned delay) { return ms + delay; }
static bool time_reached(unsigned deadline) { return ms >= deadline; }
static void gpio_put(unsigned pin, int high) {
  assert(pin == 21);
  selected = !high;
  pos = 0;
}
static void spi_write_read_blocking(int bus, uint8_t *v, uint8_t *b,
                                    int count) {
  assert(bus == spi0 && count == 1);
  *b = 255;
  if (!selected)
    return;
  ++pos;
  if (pos == 2) {
    op = *v - 64;
    assert(op == 0 || op == 8 || op == 55 || op == 41 || op == 58 || op == 17);
  }
  if (!scenario)
    return;
  if (pos == 8)
    *b = op == 17 || op == 58 || (op == 41 && scenario == 2) ? 0 : 1;
  if (op == 8 && pos > 8 && pos <= 12)
    *b = (uint8_t)(0x1aaU >> (8 * (12 - pos)));
  if (op == 58 && pos > 8 && pos <= 12)
    *b = pos == 9 ? 0xc0 : 0;
  if (op == 17 && pos > 8)
    ms++;
}
#define spi_init(a, b) ((void)0)
#define spi_deinit(a) ((void)0)
#define spi_set_baudrate(a, b) (b)
#define gpio_disable_pulls(a) ((void)0)
#define gpio_init(a) ((void)0)
#define gpio_set_function(a, b) ((void)0)
#define gpio_set_dir(a, b) ((void)0)
#define gpio_pull_up(a) ((void)0)
#define spi_read_blocking(a, b, c, d) assert(0)
#include "reader.inc"
int main(void) {
  char status[160];
  uint8_t bytes[512];
  mount_sd(status, sizeof status);
  assert(!ready && !active && !selected && !read_sd(0, bytes));
  scenario = 1;
  mount_sd(status, sizeof status);
  assert(!ready && !active && !selected && ms == 906);
  scenario = 2;
  mount_sd(status, sizeof status);
  assert(ready && !selected && !read_sd(0, bytes) && ms == 1029);
  close_sd();
  assert(!active && !selected);
  puts("Simulated absent card, 900 ms ACMD41 timeout, 120 ms token timeout and "
       "detach passed");
}
