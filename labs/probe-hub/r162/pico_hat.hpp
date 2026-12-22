#pragma once
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/spi.h"
#include "panel.hpp"
#include <cstdint>

namespace hat {
class Pico {
  static constexpr Byte address = 0x20;
  static constexpr auto pins = rpAdapter.out;
  bool started = false;
  static bool reg(Byte r, Byte data) {
    Byte tx[] = {r, data};
    return i2c_write_timeout_us(i2c0, address, tx, 2, false, 500) == 2;
  }
  static bool fetch(Byte r, Byte &data) {
    return i2c_write_timeout_us(i2c0, address, &r, 1, true, 500) == 1 &&
           i2c_read_timeout_us(i2c0, address, &data, 1, false, 500) == 1;
  }

public:
  bool supports(Mode m, uint32_t reserved) const {
    return m == Mode::RpExpander && !(reserved & (rpAdapter.mask() | i2c));
  }
  bool open(Mode) {
    i2c_init(i2c0, 400000);
    gpio_set_function(4, GPIO_FUNC_I2C);
    gpio_set_function(5, GPIO_FUNC_I2C);
    Byte pulls = 0;
    // Dedicated MCP23008, all inputs, normal polarity, pull-ups.
    if (!reg(0x00, 255) || !reg(0x01, 0) || !reg(0x06, 255) ||
        !fetch(0x06, pulls) || pulls != 255)
      return false;
    for (unsigned i = 2; i < 6; i++) {
      gpio_init(pins[i]);
      gpio_put(pins[i], i == 2);
      gpio_set_dir(pins[i], GPIO_OUT);
    }
    spi_init(spi1, 20000000);
    spi_set_format(spi1, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    gpio_set_function(pins[0], GPIO_FUNC_SPI);
    gpio_set_function(pins[1], GPIO_FUNC_SPI);
    started = true;
    return true;
  }
  bool reset(bool high) {
    gpio_put(pins[4], high);
    return true;
  }
  bool light(bool high) {
    gpio_put(pins[5], high);
    return true;
  }
  bool read(Byte &keys) {
    Byte level;
    if (!fetch(0x09, level))
      return false;
    keys = Byte(~level);
    return true;
  }
  bool command(Byte cmd, const Byte *payload, unsigned n) {
    gpio_put(pins[2], 0);
    gpio_put(pins[3], 0);
    bool ok = spi_write_blocking(spi1, &cmd, 1) == 1;
    if (n) {
      gpio_put(pins[3], 1);
      ok = ok && spi_write_blocking(spi1, payload, n) == int(n);
    }
    gpio_put(pins[2], 1);
    return ok;
  }
  void close() {
    if (started) {
      light(false);
      spi_deinit(spi1);
      for (Byte p : rpAdapter.out)
        gpio_deinit(p);
      started = false;
    }
    i2c_deinit(i2c0);
    gpio_deinit(4);
    gpio_deinit(5);
  }
};
} // namespace hat
