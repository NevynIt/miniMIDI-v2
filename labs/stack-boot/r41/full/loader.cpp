#include "bank.hpp"
#include "common.hpp"
#include "digest.h"
#include "mbedtls/sha256.h"
#include "yd_bench.hpp"

constexpr char hex[] = "0123456789abcdef";
constexpr char offer[] =
    "RP2040 B 50447350C057631C 684018 SAMPLER 1458176 " HASH;

bool match(unsigned sectors, const char *digest) {
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  if (mbedtls_sha256_starts_ret(&ctx, 0))
    return false;
  for (unsigned i = 0; i < sectors; i++) {
    watchdog_update();
    if (mbedtls_sha256_update_ret(&ctx, at(Slot + i * Sector), Sector))
      return false;
  }
  uint8_t bytes[32];
  if (mbedtls_sha256_finish_ret(&ctx, bytes))
    return false;
  mbedtls_sha256_free(&ctx);
  for (int i = 0; i < 32; i++)
    if (hex[bytes[i] >> 4] != digest[2 * i] ||
        hex[bytes[i] & 15] != digest[2 * i + 1])
      return false;
  return true;
}
bool writeSector(unsigned i, const uint8_t *src) {
  if (i >= Count)
    return false;
  unsigned off = Slot + Sector * i;
  auto irq = save_and_disable_interrupts();
  flash_range_erase(off, Sector);
  flash_range_program(off, src, Sector);
  restore_interrupts(irq);
  return !memcmp(at(off), src, Sector);
}
[[noreturn]] void launch() {
  // Boot through the candidate's own SDK vector table. Core 1 never launched.
  auto vectors = reinterpret_cast<const uint32_t *>(at(Slot + 256));
  uint32_t sp = vectors[0], pc = vectors[1];
  if (sp != 0x20042000 || pc < 0x10010101 || pc >= 0x10014000 || !(pc & 1))
    restart();
  watchdog_update();
  save_and_disable_interrupts();
  *reinterpret_cast<volatile uint32_t *>(0xe000e010) = 0;
  *reinterpret_cast<volatile uint32_t *>(0xe000e180) = 0xffffffff;
  *reinterpret_cast<volatile uint32_t *>(0xe000e280) = 0xffffffff;
  *reinterpret_cast<volatile uint32_t *>(0xe000ed94) = 0;
  *reinterpret_cast<volatile uint32_t *>(0xe000ed08) = uint32_t(vectors);
  __asm volatile("msr msp, %0\n dsb\n isb\n cpsie i\n bx %1" ::"r"(sp), "r"(pc)
                 : "memory");
  __builtin_unreachable();
}
bool witness, active, verified;
unsigned indexNext, last;
const char *state = "ORIGINAL";
bool tag(unsigned i, uint8_t v) { return full(Journal + 256 * i, v); }
void boot() {
  if (!tag(0, 0x41))
    return;
  if (!tag(1, 0x51)) {
    if (match(Count, HASH) && mark(1, 0x51))
      launch();
    state = "INVALID";
    return;
  }
  if (!tag(3, 0x42)) {
    state = tag(2, 0x73) && watchdog_enable_caused_reboot() ? "ROLLBACK_WDT"
                                                            : "BOOT_FAILED";
    return;
  }
  if ((!tag(4, 0x52) || tag(5, 0x64)) && match(Count, HASH) &&
      (tag(4, 0x52) || mark(4, 0x52)))
    launch();
  state = "BOOT_FAILED";
}
void serve(unsigned n) {
  uint8_t cmd = packet[2];
  if (cmd == 'S' && n == 5) {
    if (witness)
      return publish("C 5044187858B16B0C WITNESS");
    char msg[56] = "B 50447350C057631C ";
    strcat(msg, state);
    return publish(msg);
  }
  if (witness)
    return publish("REJECT PEER");
  if (cmd == 'R' && n == 5)
    restart();
  if (cmd == 'D' && active && n == Max) {
    unsigned i = packet[3] * 256 + packet[4];
    if (i < indexNext)
      return publish(memcmp(at(Slot + i * Sector), packet + 5, Sector)
                         ? "CONFLICT"
                         : "DUP");
    if (i != indexNext || i >= Count)
      return publish("ORDER");
    if (!writeSector(i, packet + 5))
      return publish("FLASH ERROR");
    ++indexNext;
    last = time_us_32();
    return publish("ACK");
  }
  if (n != sizeof offer + 4 || memcmp(packet + 3, offer, sizeof offer - 1))
    return publish("DENIED");
  if ((cmd == 'B' || cmd == 'P') && !active && !verified && tag(0, 255)) {
    if (cmd == 'P' && !match(352, PREFIX))
      return publish("BAD PREFIX");
    indexNext = cmd == 'P' ? 352 : 0;
    active = true;
    last = time_us_32();
    return publish(cmd == 'P' ? "RESUMED 352" : "READY");
  }
  if (cmd == 'H' && ((active && indexNext == Count) || tag(2, 0x73))) {
    active = false;
    verified = match(Count, HASH);
    last = time_us_32();
    return publish(verified ? "VERIFIED" : "BAD HASH");
  }
  if (verified &&
      ((cmd == 'F' && tag(0, 255) && mark(0, 0x41)) ||
       (cmd == 'G' && tag(2, 0x73) && tag(3, 255) && mark(3, 0x42))))
    restart();
  publish("DENIED");
}
#ifdef R73_UART
#include "../../r73/uart.inc"
#endif
unsigned service(unsigned v, unsigned key, unsigned pitch) {
  if (v != 1 || key != 60 || pitch != 1308)
    restart();
  while (true) {
    watchdog_update();
    if ((active || verified) && time_us_32() - last > 15000000)
      restart();
#ifdef R73_UART
    uart_request();
#else
    unsigned n = receive();
    if (n)
      serve(n);
#endif
  }
}
void say(const char *text) {
  uart_puts(uart0, text);
  uart_putc_raw(uart0, '\n');
}
void request(const char *line) {
  if (!strcmp(line, "ID"))
    return say("A 5044187888936B1C");
  if (*line != 'B' && *line != 'C')
    return say("INVALID");
  uint8_t addr = *line++ == 'B' ? 0x31 : 0x32;
  unsigned n = 5;
  char cmd = *line;
  packet[2] = cmd;
  if (cmd == 'D' && strlen(line) == 4) {
    unsigned i = 0;
    for (int j = 1; j <= 3; j++) {
      if (line[j] < '0' || line[j] > '9')
        return say("INDEX");
      i = i * 10 + line[j] - '0';
    }
    if (i >= Count)
      return say("RANGE");
    packet[3] = i >> 8;
    packet[4] = i;
    if (i < 4)
      memcpy(packet + 5, at(32768 + i * Sector), Sector);
    else
      sampleBlock(i - 4, packet + 5);
    n = Max;
  } else if (strlen(line) == 1 && strchr("BPHFG", cmd)) {
    memcpy(packet + 3, offer, sizeof offer - 1);
    n += sizeof offer - 1;
  } else if (strlen(line) != 1 || !strchr("SRMN", cmd))
    return say("INVALID");
  serial++;
  packet[0] = serial >> 8;
  packet[1] = serial;
  seal(packet, n);
  if (i2c_write_timeout_us(i2c1, addr, packet, n, false, 650000) != int(n))
    return say("NO WRITE");
  if (addr == 0x31 && strchr("FGR", cmd))
    return say("SENT");
  watchdog_update();
  // Long flash scans and mixes can service IRQs while computing. Poll the
  // same sequence number without repeating the command.
  bool slow = cmd == 'P' || cmd == 'H' || cmd == 'M' || cmd == 'N';
  sleep_ms(cmd == 'D' ? 90 : 6);
  for (unsigned poll = 0; poll < (slow ? 150u : 1u); poll++) {
    watchdog_update();
    if (i2c_read_timeout_us(i2c1, addr, tx, Answer, false, 40000) == Answer &&
        !crc(tx, Answer) && tx[0] == packet[0] && tx[1] == packet[1] &&
        !tx[Answer - 3])
      return say(reinterpret_cast<char *>(tx + 2));
    if (slow)
      sleep_ms(30);
  }
  say("NO REPLY");
}
void controller() {
  uart_init(uart0, 115200);
  gpio_pull_up(1);
  gpio_set_function(0, GPIO_FUNC_UART);
  gpio_set_function(1, GPIO_FUNC_UART);
  char line[16];
  unsigned n = 0;
  while (true) {
    watchdog_update();
    if (!uart_is_readable(uart0))
      continue;
    char c = uart_getc(uart0);
    if (c == '\n') {
      if (n && n < sizeof line) {
        line[n] = 0;
        request(line);
      }
      n = 0;
    } else if (c < ' ' || c > '~')
      n = sizeof line;
    else if (n < sizeof line)
      line[n++] = c;
  }
}
int main() {
  watchdog_enable(1800, false);
  for (unsigned i = 26; i <= 27; i++) {
    gpio_init(i);
    gpio_pull_up(i);
  }
  sleep_ms(1);
  auto a = gpio_get_all();
  sleep_ms(1);
  auto strap = yd::identify(a, gpio_get_all());
  const uint8_t ids[][8] = {{0x50, 0x44, 0x18, 0x78, 0x88, 0x93, 0x6B, 0x1C},
                            {0x50, 0x44, 0x18, 0x78, 0x58, 0xb1, 0x6b, 0x0c},
                            {0x50, 0x44, 0x73, 0x50, 0xc0, 0x57, 0x63, 0x1c}};
  uint8_t id[8], cmd[4] = {0x9f}, jedec[4];
  auto irq = save_and_disable_interrupts();
  flash_get_unique_id(id);
  flash_do_cmd(cmd, jedec, 4);
  restore_interrupts(irq);
  if (strap > 2 || memcmp(ids[strap], id, 8) ||
      (strap == 2 && (jedec[1] != 0x68 || jedec[2] != 0x40 || jedec[3] != 24)))
    while (true)
      watchdog_update();
  if (strap == 2) {
    boot();
#ifdef R73_UART
    uart_init(uart0, 115200);
    gpio_pull_up(1);
    gpio_set_function(0, GPIO_FUNC_UART);
    gpio_set_function(1, GPIO_FUNC_UART);
    using Run = void (*)(decltype(&service), unsigned);
    reinterpret_cast<Run>(at(32768) + 1)(service, 0);
    restart();
#endif
  }
  pins();
  if (!strap)
    controller();
  witness = strap == 1;
  i2c_slave_init(i2c1, witness ? 0x32 : 0x31, event);
  if (!witness) {
    using Run = void (*)(decltype(&service), unsigned);
    reinterpret_cast<Run>(at(32768) + 1)(service, 0);
  }
  while (true) {
    watchdog_update();
    unsigned n = receive();
    if (n)
      serve(n);
  }
}
