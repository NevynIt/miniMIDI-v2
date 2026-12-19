// R13 timing fixture adapted from DSP-VM 49f5c3a sampler/pico/main.cpp.
#include "hardware/clocks.h"
#include "pico/stdlib.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include "disk.hpp"

// Probe Hub reads the flash UID on SWD before loading this SRAM-only image.
extern "C" {
char uid[17] __attribute__((section(".uninitialized_data.r12")));
}
static FATFS fs;
static FIL file;
static char line[1024];
static bool mounted;
static uint8_t bytes[4096];
static void print(const char *fmt, ...) {
  char text[512];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(text, sizeof(text), fmt, ap);
  va_end(ap);
  uart_puts(uart0, text);
}
static bool allowed(const char *p) {
  return !strstr(p, "..") && !strchr(p, ':') && !strchr(p, '\\') && *p != '/';
}
static DWORD map[4096];
static unsigned latency[1024];
static bool bound;
static bool bind(char *p) {
  if (bound && f_close(&file))
    return false;
  bound = false;
  if (!allowed(p) || f_open(&file, p, FA_READ))
    return false;
  file.cltbl = map;
  map[0] = 4096;
  UINT n;
  if (f_lseek(&file, CREATE_LINKMAP) || f_lseek(&file, 0) ||
      f_read(&file, bytes, 12, &n) || n != 12 || memcmp(bytes, "RIFF", 4) ||
      (memcmp(bytes + 8, "sfbk", 4) && memcmp(bytes + 8, "WAVE", 4)))
    return false;
  bound = true;
  card::burst = true;
  print("bound %u %.4s %u\n", unsigned(f_size(&file)), bytes + 8,
        unsigned(map[0] - 2) / 2);
  return true;
}
static bool measure(unsigned streams) {
  if (!bound ||
      (streams && streams != 1 && streams != 2 && streams != 4 && streams != 8))
    return false;
  unsigned seed = 13, before = card::reads;
  for (unsigned i = 0; i < 1024; i++) {
    if (uart_is_readable(uart0))
      return false;
    seed = 1664525u * seed + 1013904223u;
    unsigned page =
        32 + (streams ? (i % streams) * 512 + i / streams : seed >> 28);
    unsigned pos = page * 2048;
    UINT n;
    if (pos + 2048 > f_size(&file))
      return false;
    auto t = time_us_32();
    if (f_lseek(&file, pos) || f_tell(&file) != pos ||
        f_read(&file, bytes, 2048, &n) || n != 2048)
      return false;
    latency[i] = time_us_32() - t;
  }
  if (card::reads - before != 4096)
    return false;
  print("us\n");
  for (auto t : latency)
    print("%u\n", t);
  return true;
}
static void handle(char *c) {
  if (!strcmp(c, "who")) {
    print("R12 A %s %u\n", uid, clock_get_hz(clk_sys));
  } else if (!strcmp(c, "card") && !mounted) {
    FRESULT error = f_mount(&fs, "", 1);
    mounted = error == FR_OK;
    if (mounted)
      card::speed = spi_set_baudrate(spi1, 21000000);
    print("mount=%u status=%u sectors=%u spi=%u fmt=%u cmd=%u cid=", error,
          card::status, card::sectors, card::speed, fs.fs_type, card::command);
    for (auto v : card::cid)
      print("%02x", v);
    print("\n");
  } else if (!strcmp(c, "stats")) {
    print("sectors=%u failures=%u worst=%u\n", card::reads, card::failures,
          card::worst);
  } else if (!mounted || !card::ready)
    print("ERR inactive\n");
  else if (!strncmp(c, "bind ", 5)) {
    if (!bind(c + 5))
      print("ERR bind\n");
  } else if (!strncmp(c, "run ", 4)) {
    if (!measure(atoi(c + 4)))
      print("ERR read\n");
  } else if (!strncmp(c, "ls ", 3) && allowed(c + 3)) {
    DIR dir;
    FILINFO info;
    auto err = f_opendir(&dir, c + 3);
    if (err == FR_OK) {
      for (int i = 0; i < 8192; ++i) {
        err = f_readdir(&dir, &info);
        if (err || !info.fname[0])
          break;
        if (info.fname[0] == '.' || (info.fattrib & (AM_HID | AM_SYS)))
          continue;
        print("%c %u %s\n", info.fattrib & AM_DIR ? 'D' : 'F',
              unsigned(info.fsize), info.fname);
      }
      f_closedir(&dir);
    }
    print("end %u\n", err);
  } else
    print("ERR command\n");
}
int main() {
  // Core 1 stays halted during this SRAM test. Keep the 1 MHz timer running.
  timer_hw->dbgpause = 0;
  gpio_pull_up(yd::uart_rx);
  for (int pin : {26, 27}) {
    gpio_init(pin);
    gpio_pull_up(pin);
  }
  busy_wait_ms(5);
  auto first = gpio_get_all();
  busy_wait_ms(3);
  if (yd::identify(first, gpio_get_all()) || strcmp(uid, "5044187888936B1C"))
    return 1;
  uart_init(uart0, 115200);
  gpio_set_function(0, GPIO_FUNC_UART);
  gpio_set_function(1, GPIO_FUNC_UART);
  uart_set_translate_crlf(uart0, false);
  card::setupDma();
  unsigned n = 0;
  for (;;) {
    char ch = uart_getc(uart0);
    if (ch == '\n') {
      line[n] = 0;
      handle(line);
      n = 0;
    } else if (ch != '\r' && n + 1 < sizeof(line))
      line[n++] = ch;
  }
}
