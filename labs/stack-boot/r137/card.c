#include "hardware/spi.h"
#include "hardware/structs/io_bank0.h"
#include "pico/stdlib.h"
#include "reader.h"
#include <stdio.h>
#include <string.h>
enum { CS = 21 };
static bool active, ready, hc;
static uint8_t sector[512];
static uint8_t x(uint8_t v) {
  uint8_t b;
  spi_write_read_blocking(spi0, &v, &b, 1);
  return b;
}
static void release(void) {
  gpio_put(CS, 1);
  x(255);
}
static uint8_t command(unsigned n, uint32_t a) {
  release();
  gpio_put(CS, 0);
  x(255);
  x(64 + n);
  x(a >> 24);
  x(a >> 16);
  x(a >> 8);
  x(a);
  x(n == 0 ? 0x95 : n == 8 ? 0x87 : 1);
  for (int i = 0; i < 16; i++) {
    uint8_t b = x(255);
    if (!(b & 128))
      return b;
  }
  return 255;
}
static uint32_t word(void) {
  uint32_t v = 0;
  for (int i = 0; i < 4; i++)
    v = v * 256 + x(255);
  return v;
}
void close_sd(void) {
  if (active) {
    release();
    spi_deinit(spi0);
    for (unsigned p = 18; p <= 21; p++) {
      gpio_init(p);
      gpio_disable_pulls(p);
    }
  }
  active = ready = hc = false;
}
bool sd_ready(void) { return ready; }
void mount_sd(char *out, size_t cap) {
  close_sd();
  gpio_init(CS);
  gpio_put(CS, 1);
  gpio_set_dir(CS, GPIO_OUT);
  spi_init(spi0, 300000);
  for (unsigned p = 18; p <= 20; p++)
    gpio_set_function(p, GPIO_FUNC_SPI);
  gpio_pull_up(20);
  active = true;
  sleep_ms(3);
  for (int i = 0; i < 16; i++)
    x(255);
  int reset = 255;
  for (int i = 0; i < 12 && reset != 1; i++)
    reset = command(0, 0);
  int v = reset == 1 ? command(8, 0x1aa) : 255;
  unsigned echo = v == 1 ? word() : 0;
  int a = 255;
  absolute_time_t until = make_timeout_time_ms(900);
  if (echo == 0x1aa || v == 5) {
    do {
      if (command(55, 0) > 1)
        break;
      a = command(41, v == 1 ? 0x40000000 : 0);
      if (a)
        sleep_ms(2);
    } while (a == 1 && !time_reached(until));
  }
  unsigned ocr = a == 0 && command(58, 0) == 0 ? word() : 0;
  hc = (ocr & 0x40000000) != 0;
  ready = (ocr >> 31) && (hc || command(16, 512) == 0);
  release();
  unsigned rate = spi_set_baudrate(spi0, 4000000);
  snprintf(
      out, cap,
      "SD ready=%u cmd0=%d cmd8=%d echo=%x acmd41=%d ocr=%08x hc=%u hz=%u\n",
      ready, reset, v, echo, a, ocr, hc, rate);
  if (!ready)
    close_sd();
}
bool read_sd(uint32_t lba, uint8_t *data) {
  if (!data || !ready || (!hc && lba > 0x7fffff))
    return false;
  bool ok = false;
  if (command(17, hc ? lba : lba * 512) == 0) {
    absolute_time_t until = make_timeout_time_ms(120);
    uint8_t token;
    do {
      token = x(255);
    } while (token == 255 && !time_reached(until));
    if (token == 254) {
      spi_read_blocking(spi0, 255, data, 512);
      uint16_t crc = 0;
      for (int i = 0; i < 512; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (int j = 0; j < 8; j++)
          crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
      }
      unsigned hi = x(255);
      ok = crc == (hi * 256 + x(255));
    }
  }
  release();
  return ok;
}
bool extra(const char *s, char *out, size_t cap) {
  unsigned long lba;
  extern bool voice_command(const char *, char *, size_t);
  extern bool rendering(void);
  if (voice_command(s, out, cap))
    return true;
  if (rendering()) {
    strcpy(out, "BUSY\n");
    return true;
  }
  if (!strcmp(s, "sd"))
    mount_sd(out, cap);
  else if (!strcmp(s, "off")) {
    close_sd();
    strcpy(out, "OK off\n");
  } else if (!strcmp(s, "status")) {
    unsigned oe = 0;
    for (unsigned pin = 18; pin <= 21; pin++)
      if (io_bank0_hw->io[pin].status & IO_BANK0_GPIO0_STATUS_OETOPAD_BITS)
        oe |= 1u << pin;
    snprintf(out, cap, "SD active=%u ready=%u oe=%x\n", active, ready, oe);
  } else if (sscanf(s, "read %lu", &lba) == 1) {
    if (!read_sd(lba, sector))
      strcpy(out, "ERR read\n");
    else {
      const char hex[] = "0123456789abcdef";
      for (unsigned i = 0; i < 512; i++) {
        out[2 * i] = hex[sector[i] >> 4];
        out[2 * i + 1] = hex[sector[i] & 15];
      }
      strcpy(out + 1024, "\n");
    }
  } else
    return false;
  return true;
}
