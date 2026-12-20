#pragma once
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "pico/i2c_slave.h"
#include "pico/stdlib.h"
#include <cstring>

constexpr unsigned Slot = 65536, Count = 356, Sector = 4096,
                   Size = Count * Sector;
constexpr unsigned Journal = 40960;
static_assert(Slot + Size < 0x1f0000);
inline const uint8_t *at(unsigned o) {
  return reinterpret_cast<const uint8_t *>(XIP_BASE + o);
}
inline bool full(unsigned off, uint8_t v) {
  for (unsigned i = 0; i < 256; i++)
    if (at(off)[i] != v)
      return false;
  return true;
}
inline bool mark(unsigned i, uint8_t v) {
  unsigned o = Journal + i * 256;
  if (!full(o, 255))
    return false;
  uint8_t buf[256];
  memset(buf, v, 256);
  auto irq = save_and_disable_interrupts();
  flash_range_program(o, buf, 256);
  restore_interrupts(irq);
  return full(o, v);
}
[[noreturn]] inline void restart() {
  watchdog_reboot(0, 0, 20);
  while (true)
    tight_loop_contents();
}
inline void pins() {
  i2c_init(i2c1, 100000);
  for (uint i = 2; i <= 3; i++) {
    gpio_set_function(i, GPIO_FUNC_I2C);
    gpio_pull_up(i);
  }
}
constexpr unsigned Max = 4103, Answer = 60;
static uint8_t rx[Max], tx[Answer], packet[Max];
static volatile unsigned length, pending, position;
static uint16_t serial;
uint16_t crc(const uint8_t *p, unsigned n) {
  uint16_t c = 0xffff;
  while (n--) {
    c ^= uint16_t(*p++) << 8;
    for (int i = 0; i < 8; i++)
      c = (c & 0x8000) ? (c << 1) ^ 0x1021 : c << 1;
  }
  return c;
}
void seal(uint8_t *buf, unsigned n) {
  auto c = crc(buf, n - 2);
  buf[n - 2] = c >> 8;
  buf[n - 1] = c;
}
void publish(const char *s) {
  uint8_t buf[Answer] = {uint8_t(serial >> 8), uint8_t(serial)};
  strncpy(reinterpret_cast<char *>(buf + 2), s, Answer - 5);
  seal(buf, Answer);
  auto irq = save_and_disable_interrupts();
  memcpy(tx, buf, Answer);
  restore_interrupts(irq);
}
void event(i2c_inst_t *bus, i2c_slave_event_t ev) {
  if (ev == I2C_SLAVE_RECEIVE) {
    auto byte = i2c_read_byte_raw(bus);
    if (!pending) {
      if (length < Max)
        rx[length] = byte;
      if (length <= Max)
        length = length + 1;
    }
  } else if (ev == I2C_SLAVE_REQUEST) {
    i2c_write_byte_raw(bus, tx[position % Answer]);
    position = position + 1;
  } else {
    if (length)
      pending = length;
    length = position = 0;
  }
}
unsigned receive() {
  unsigned n = pending;
  if (!n)
    return 0;
  auto irq = save_and_disable_interrupts();
  if (n <= Max)
    memcpy(packet, rx, n);
  pending = 0;
  restore_interrupts(irq);
  if (n < 5 || n > Max || crc(packet, n))
    return 0;
  serial = packet[0] * 256 + packet[1];
  return n;
}
inline void number(char *dest, uint32_t v) {
  for (unsigned i = 0; i < 8; i++)
    dest[7 - i] = "0123456789abcdef"[(v >> (4 * i)) & 15];
}
