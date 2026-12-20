// R83, probed YD A only. R82's SRAM handshake and SysTick clock.
// No USB stack, PIO, SD, shared bus, microphone, amplifier or other audio I/O.
#include "hardware/clocks.h"
#include "hardware/structs/systick.h"
#include "hardware/watchdog.h"
#include "native.cpp"
#include "pico/stdlib.h"
#include "trial.hpp"

extern "C" {
char __uninitialized_ram(r83_uid)[17];
volatile unsigned proof[8];
extern unsigned char __StackTop;
extern unsigned char __StackBottom;
}
namespace {
[[noreturn]] void leave() {
  watchdog_reboot(0, 0, 10);
  for (;;)
    tight_loop_contents();
}
constexpr unsigned dye = 0x5ca1ab1e;
uintptr_t bottom() {
  return reinterpret_cast<uintptr_t>(&__StackBottom) + 64;
}
uintptr_t top() {
  return reinterpret_cast<uintptr_t>(&__StackTop);
}
struct Timer {
  unsigned wall = 0;
  __attribute__((noinline)) void mark() {
    uintptr_t sp;
    asm volatile("mrs %0, msp" : "=r"(sp)::"memory");
    if (sp <= bottom() + 128 || sp > top() || top() - bottom() != 16384 - 64) leave();
    for (auto p = bottom(); p < sp - 64; p += 4)
      *reinterpret_cast<volatile unsigned *>(p) = dye;
  }
  __attribute__((noinline)) unsigned depth() {
    auto p = bottom();
    while (p < top() && *reinterpret_cast<volatile unsigned *>(p) == dye)
      p += 4;
    if (p == bottom()) leave();
    return top() - p;
  }
  void service() {
    watchdog_update();
    wall = time_us_32();
  }
  inline unsigned read() {
    asm volatile("" ::: "memory");
    unsigned t = systick_hw->cvr;
    asm volatile("" ::: "memory");
    return t;
  }
  void check(trial::Stats &s) {
    if (time_us_32() - wall >= 130000) s.error |= 64; // SysTick wraps after 134.2 ms
  }
  void sample(int16_t) {}
};

void execute() {
  uint8_t cmd[4];
  uart_read_blocking(uart0, cmd, sizeof cmd);
  auto [id, width, render, seal] = cmd;
  if (id >= std::size(trial::cases) || (width != 32 && width != 48 && width != 64) || render > 1 ||
      (id ^ width ^ render ^ 0x83) != seal)
    leave();
  static unsigned serial = 0;
  Timer timer;
  trial::player.run(id, width, render, ++serial, timer);
  auto &packet = trial::player.packet;
  auto &s = packet.s;
  s.timer = proof[4];
  packet.seal();
  watchdog_update();
  // Streaming the complete response is intentionally outside the timing path.
  uart_write_blocking(uart0, reinterpret_cast<uint8_t *>(&packet), sizeof s + 4 * s.words);
  uart_tx_wait_blocking(uart0);
}
} // namespace

int main() {
  timer_hw->dbgpause = 0;
  watchdog_enable(4500, false);
  proof[0] = 0x52383301;
  proof[1] = clock_get_hz(clk_sys);
  proof[2] = clock_get_hz(clk_peri);
  proof[3] = std::memcmp("5044187888936B1C", r83_uid, sizeof r83_uid);
  if (proof[3] || proof[1] != 125000000 || proof[2] != 125000000) leave();
  for (unsigned pin : {26u, 27u}) {
    gpio_init(pin);
    gpio_pull_up(pin);
  }
  for (int k = 0; k < 2; k++) {
    busy_wait_ms(1);
    if (gpio_get_all() & (3u << 26)) leave();
  }
  proof[0] = 0x52383302;
  systick_hw->csr = 0;
  systick_hw->rvr = 0xffffff;
  systick_hw->cvr = 0;
  systick_hw->csr = 5;
  unsigned begin = time_us_32();
  while (time_us_32() == begin)
    tight_loop_contents();
  begin = time_us_32();
  unsigned tick = systick_hw->cvr;
  while (time_us_32() - begin < 5000)
    tight_loop_contents();
  proof[4] = (tick - systick_hw->cvr) & 0xffffff;
  proof[5] = uart_init(uart0, 115200);
  gpio_pull_up(1);
  gpio_set_function(0, GPIO_FUNC_UART);
  gpio_set_function(1, GPIO_FUNC_UART);
  uart_set_fifo_enabled(uart0, true);
  proof[0] = 0x52383303;
  bool asked = false;
  unsigned last = time_us_32();
  const auto start = last;
  while (time_us_32() - last < 15000000 && time_us_32() - start < 360000000) {
    watchdog_update();
    if (!uart_is_readable(uart0)) continue;
    char c = uart_getc(uart0);
    if (c == '?') {
      asked = true;
      uart_puts(uart0, "R83 A 5044187888936B1C 125000000 RAM\n");
    } else if (asked && c == '!')
      execute();
    else if (c == 'X')
      leave();
    else
      continue;
    last = time_us_32();
  }
  leave();
}
