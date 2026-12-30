#pragma once
#include "hardware/clocks.h"
#include "hardware/pio.h"

// R177 GP16 WS2812 on PIO1. GRB bytes, 10 PIO cycles per bit.
inline void beginLight() {
  static const uint16_t code[] = {0x6221, 0x1123, 0x1400, 0xa442};
  static const pio_program_t prog = {code, 4, 0};
  pio_add_program(pio1, &prog);
  pio_gpio_init(pio1, 16);
  pio_sm_set_consecutive_pindirs(pio1, 0, 16, 1, true);
  auto c = pio_get_default_sm_config();
  sm_config_set_wrap(&c, 0, 3);
  sm_config_set_sideset(&c, 1, false, false);
  sm_config_set_sideset_pins(&c, 16);
  sm_config_set_out_shift(&c, false, true, 24);
  sm_config_set_clkdiv(&c, clock_get_hz(clk_sys) / 8000000.f);
  pio_sm_init(pio1, 0, 0, &c);
  pio_sm_set_enabled(pio1, 0, true);
  pio_sm_put(pio1, 0, 0x00000500);
}
inline void statusLight(uint32_t now, unsigned flashes, bool note) {
  static uint32_t last;
  if (now - last < 20000 || pio_sm_is_tx_fifo_full(pio1, 0))
    return;
  last = now;
  const auto phase = (now / 1000) % 2400;
  auto color = flashes == 0                                 ? 0x060000u
               : phase < flashes * 300 && phase % 300 < 130 ? 0x000600u
                                                            : 0u;
  pio_sm_put(pio1, 0, (note ? 0x000008u : color) << 8);
}
