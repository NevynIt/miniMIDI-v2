#pragma once
#ifdef APC_R9_LINE
#include "hardware/dma.h"
#include "line.pio.h"
// R9 front WeAct only, after commissioning. PIO0/1 and DMA7 belong to USB.
// No GPIO changes until explicit activation. Clocks are common to the amp
// and DAC, so hold the separate speaker data low for the entire session.
namespace line {
constexpr unsigned sm = 0, bclk = 18, amp = 20, data = 22;
constexpr int count = 96;
constexpr uint32_t mask = (3u << bclk) | (1u << data);
inline int channel = -1;
inline volatile bool full[2]{};
inline int active = -1, readIndex = 0;
inline uint32_t zero[count]{};
inline uint32_t banks[2][count];
inline int next = 0;
inline unsigned offset = 0;
inline void start() {
  active = full[readIndex] ? readIndex : -1;
  if (active >= 0)
    readIndex ^= 1;
  dma_channel_set_read_addr(channel, active < 0 ? zero : banks[active], false);
  dma_channel_set_trans_count(channel, count, true);
}
inline void done() {
  dma_channel_acknowledge_irq1(channel);
  if (active >= 0)
    full[active] = false;
  start();
}
inline void enable() {
  if (channel < 0) {
    pio_sm_claim(pio2, sm);
    offset = pio_add_program(pio2, &line_program);
    channel = dma_claim_unused_channel(true);
    irq_set_exclusive_handler(DMA_IRQ_1, done);
  }
  gpio_init(amp);
  gpio_put(amp, false);
  gpio_set_dir(amp, GPIO_OUT);
  auto cfg = line_program_get_default_config(offset);
  sm_config_set_sideset_pins(&cfg, bclk);
  sm_config_set_out_pins(&cfg, data, 1);
  sm_config_set_out_shift(&cfg, false, false, 32);
  sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
  sm_config_set_clkdiv(&cfg, clock_get_hz(clk_sys) / 12288000.f);
  pio_sm_init(pio2, sm, offset, &cfg);
  pio_sm_set_pins_with_mask(pio2, sm, 0, mask);
  pio_sm_set_pindirs_with_mask(pio2, sm, mask, mask);
  for (unsigned pin : {bclk, bclk + 1, data})
    pio_gpio_init(pio2, pin);
  pio_sm_exec(pio2, sm, pio_encode_set(pio_x, 0));
  pio_sm_exec(pio2, sm, pio_encode_set(pio_y, 30));
  pio_sm_exec(pio2, sm, pio_encode_pull(false, false));
  memset(banks, 0, sizeof banks);
  auto d = dma_channel_get_default_config(channel);
  channel_config_set_dreq(&d, pio_get_dreq(pio2, sm, true));
  channel_config_set_read_increment(&d, true);
  channel_config_set_write_increment(&d, false);
  dma_channel_configure(channel, &d, &pio2->txf[sm], zero, count, false);
  next = readIndex = 0;
  full[0] = false;
  full[1] = false;
  dma_channel_acknowledge_irq1(channel);
  dma_channel_set_irq1_enabled(channel, true);
  irq_set_enabled(DMA_IRQ_1, true);
  start();
  pio_sm_set_enabled(pio2, sm, true);
}
inline bool ready() { return !full[next]; }
inline void push(const int16_t *pcm) {
  for (int i = 0; i < count; i++)
    banks[next][i] = uint32_t(uint16_t(pcm[i])) << 16;
  __dmb();
  full[next] = true;
  next ^= 1;
}
inline void disable() {
  irq_set_enabled(DMA_IRQ_1, false);
  dma_channel_set_irq1_enabled(channel, false);
  dma_channel_abort(channel);
  pio_sm_set_enabled(pio2, sm, false);
  pio_sm_set_pins_with_mask(pio2, sm, 0, mask);
  pio_sm_clear_fifos(pio2, sm);
}
} // namespace line
#endif
