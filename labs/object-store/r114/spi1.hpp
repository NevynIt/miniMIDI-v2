#pragma once
#include "hardware/gpio.h"
#include "hardware/spi.h"
#include "sd_reader.hpp"

// R9 adapter, post-identification only. Does not initialize or probe a card.
// Use after verifying SPI1 and CS, closing the writer and locking the volume.
namespace r114 {
struct AlphaSpi {
  void select(bool asserted) { gpio_put(13, !asserted); }
  uint8_t exchange(uint8_t out) {
    uint8_t in;
    spi_write_read_blocking(spi1, &out, &in, 1);
    return in;
  }
};
} // namespace r114
