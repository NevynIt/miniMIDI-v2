#include <initializer_list>
#ifdef R41
#include "pico/i2c_slave.h"
#endif
// Fixed YD-B trial. Single core. This service owns flash and the watchdog.
// Transport adapters must provide one complete bounded line per request.
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "mbedtls/sha256.h"
#include "pico/stdlib.h"
#include "pins.h"
#include "yd_bench.hpp"
#include <cstring>

namespace {
constexpr unsigned Old = 32768, New = 36864, Journal = 40960, Page = 256;

constexpr char offer[] =
    "BEGIN RP2040 B 50447350C057631C 684018 ABI1 2 4096 " HASH2;
constexpr char hex[] = "0123456789abcdef";
const uint8_t *at(unsigned off) {
  return reinterpret_cast<const uint8_t *>(XIP_BASE + off);
}
#ifdef R41
void publish(const char *s);
void poll_bus(unsigned pitch=0);
void start_bus();
bool auxiliary();
#endif
void reply(const char *s) {
#ifdef R41
  publish(s);
#else
  uart_puts(uart0, s);
  uart_putc_raw(uart0, '\n');
#endif
}
[[noreturn]] void reboot() {
  uart_tx_wait_blocking(uart0);
  watchdog_reboot(0, 0, 20);
  while (true)
    tight_loop_contents();
}
bool hashOK(unsigned off, const char *expected) {
  uint8_t h[32];
  if (mbedtls_sha256_ret(at(off), 4096, h, 0))
    return false;
  for (unsigned i = 0; i < 32; i++)
    if (expected[2 * i] != hex[h[i] >> 4] ||
        expected[2 * i + 1] != hex[h[i] & 15])
      return false;
  return true;
}
bool write(unsigned off, const uint8_t *buf) {
  auto irq = save_and_disable_interrupts();
  flash_range_program(off, buf, Page);
  restore_interrupts(irq);
  return !memcmp(at(off), buf, Page);
}
bool filled(unsigned off, uint8_t v) {
  for (unsigned i = 0; i < Page; i++)
    if (at(off)[i] != v)
      return false;
  return true;
}
unsigned record = Journal;
enum Mark : unsigned { Open = 0, Arm = 256, Spent = 512, Good = 768 };
bool mark(Mark m, uint8_t value) {
  uint8_t buf[Page];
  memset(buf, value, Page);
  return filled(record + m, 255) && write(record + m, buf);
}
bool compatible() {
  for (uint i : {26u, 27u}) {
    gpio_init(i);
    gpio_pull_up(i);
  }
  sleep_ms(1);
  auto a = gpio_get_all();
  sleep_ms(1);
  if (yd::identify(a, gpio_get_all()) != 2)
    return false;
  uint8_t id[8], cmd[4] = {0x9f}, result[4];
  auto irq = save_and_disable_interrupts();
  flash_get_unique_id(id);
  flash_do_cmd(cmd, result, 4);
  restore_interrupts(irq);
  const uint8_t expected[8] = {0x50, 0x44, 0x73, 0x50, 0xc0, 0x57, 0x63, 0x1c};
  return !memcmp(id, expected, 8) && result[1] == 0x68 && result[2] == 0x40 &&
         result[3] == 24;
}
bool receiving, verified, trial, healthy;
unsigned nextPage, version = 1, last;
const char *state = "ORIGINAL";
int nibble(char c) {
  auto p = strchr(hex, c);
  return p && c ? int(p - hex) : -1;
}
void command(const char *line) {
  if (!strcmp(line, "STATUS")) {
    reply(version == 2 ? "B 50447350C057631C v2 CONFIRMED" : state);
    return;
  }
  if (!strcmp(line, "RESET"))
    reboot();
  if (version != 1)
    return reply("LOCKED");
  if (!strncmp(line, "BEGIN ", 6)) {
    if (strcmp(line, offer))
      return reply("REJECT TARGET_OR_IMAGE");
    if (receiving || verified || record >= 49152)
      return reply("BUSY");
    if (!mark(Open, 0x40))
      reboot();
    auto irq = save_and_disable_interrupts();
    flash_range_erase(New, 4096);
    restore_interrupts(irq);
    receiving = true;
    nextPage = 0;
    last = time_us_32();
    return reply("READY");
  }
  if (receiving && strlen(line) == 514 && line[0] == 'P') {
    int index = nibble(line[1]);
    if (index < 0)
      return reply("INDEX");
    uint8_t buf[Page];
    for (unsigned i = 0; i < Page; i++) {
      int a = nibble(line[2 + 2 * i]), b = nibble(line[3 + 2 * i]);
      if (a < 0 || b < 0)
        return reply("HEX");
      buf[i] = uint8_t(a * 16 + b);
    }
    unsigned off = New + index * Page;
    if (unsigned(index) < nextPage)
      return reply(memcmp(at(off), buf, Page) ? "CONFLICT" : "DUP");
    if (unsigned(index) != nextPage)
      return reply("ORDER");
    if (!write(off, buf))
      reboot();
    last = time_us_32();
    if (++nextPage != 16)
      return reply("ACK");
    receiving = false;
    verified = hashOK(New, HASH2);
    reply(verified ? "VERIFIED" : "BAD HASH");
    if (!verified)
      reboot();
    return;
  }
  if (verified &&
      (!strcmp(line, "ACTIVATE " HASH2) || !strcmp(line, "STALL " HASH2))) {
    if (!hashOK(New, HASH2) || !mark(Arm, *line == 'S' ? 0x22 : 0x11))
      reboot();
    reply("ARMED");
    reboot();
  }
  reply("DENIED");
}
unsigned service(unsigned v, unsigned key, unsigned value) {
  if (!healthy) {
    if (v != version || key != 60 || value != (v == 1 ? TEST1 : TEST2))
      reboot();
    if (trial && !mark(Good, 0x88))
      reboot();
    healthy = true;
#ifdef R41
    start_bus();
#endif
  }
  if ((receiving || verified) && time_us_32() - last > 1500000)
    reboot();
  watchdog_update();
#ifdef R41
  poll_bus(value);
#else
  static bool waiting;
  if (waiting) {
    char response[] = "NOTE 00 0000";
    response[5] = hex[key >> 4];
    response[6] = hex[key & 15];
    for (unsigned j = 0; j < 4; j++)
      response[11 - j] = hex[(value >> (4 * j)) & 15];
    reply(response);
    waiting = false;
  }
  static char line[520];
  static unsigned n;
  if (uart_is_readable(uart0)) {
    char c = uart_getc(uart0);
    if (c == '\n') {
      if (n && n < sizeof line) {
        line[n] = 0;
        if (n == 3 && line[0] == 'N' && line[1] >= '0' && line[1] <= '7' &&
            nibble(line[2]) >= 0) {
          waiting = true;
          n = 0;
          return 16 * nibble(line[1]) + nibble(line[2]);
        } else
          command(line);
      }
      n = 0;
    } else if (c < ' ' || c > '~')
      n = sizeof line;
    else if (n < sizeof line)
      line[n++] = c;
  }
#endif
  return 60;
}
#ifdef R41
#include "bus.inc"
#endif
} // namespace
int main() {
  uart_init(uart0, 115200);
  gpio_pull_up(1);
  gpio_set_function(0, GPIO_FUNC_UART);
  gpio_set_function(1, GPIO_FUNC_UART);
  watchdog_enable(800, false);
#ifdef R41
  if (auxiliary()) return 1;
#endif
  if (!compatible() || !hashOK(Old, HASH1)) {
    reply("RESCUE ONLY");
    while (true)
      watchdog_update();
  }
  // Append-only four-page records. A torn page never grants authority.
  while (record < 49152 && !filled(record, 255))
    record += 1024;
  bool stall = false;
  state = "B 50447350C057631C v1 ORIGINAL";
  if (record > Journal) {
    record -= 1024;
    bool armed = filled(record + Arm, 0x11);
    stall = filled(record + Arm, 0x22);
    state = "B 50447350C057631C v1 INTERRUPTED";
    if (filled(record, 0x40) && (armed || stall) && hashOK(New, HASH2)) {
      state = watchdog_enable_caused_reboot()
                  ? "B 50447350C057631C v1 ROLLBACK_WDT"
                  : "B 50447350C057631C v1 ROLLBACK";
      if (filled(record + Spent, 255) && filled(record + Good, 255)) {
        if (mark(Spent, 0x44)) {
          trial = true;
          version = 2;
        }
      } else if (armed && filled(record + Spent, 0x44) &&
                 filled(record + Good, 0x88))
        version = 2;
    }
    if (version == 1)
      record += 1024;
  }
  using Run = void (*)(decltype(&service), unsigned);
  auto run = reinterpret_cast<Run>(at(version == 1 ? Old : New) + 1);
  run(service, trial && stall);
  reboot();
}
