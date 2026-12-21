#pragma once
#include "hardware/spi.h"
// One SPI reset, observing GP10..13 together through a separate input-only SM.
// No pin search. MISO stays input. No sector or filesystem commands.
namespace card {
static uint32_t samples[4096]; // 32768 pad nibbles at 12 MHz
static constexpr unsigned clk = 10, mosi = 11, miso = 12, cs = 13, channel = 6;
static constexpr uint8_t cmd[] = {0x40, 0, 0, 0, 0, 0x95};
static void probe(char *out, size_t cap) {
    for (unsigned pin : {cs, miso, mosi, clk}) {
        gpio_init(pin);
        gpio_pull_up(pin);
        gpio_set_drive_strength(pin, GPIO_DRIVE_STRENGTH_2MA);
    }
    gpio_put(cs, true);
    gpio_set_dir(cs, true);
    const unsigned hz = spi_init(spi1, 300000);
    spi_set_format(spi1, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    for (unsigned pin : {clk, mosi, miso})
        gpio_set_function(pin, GPIO_FUNC_SPI);
    sleep_ms(5);
    bool safe = verify::raw(cs) && !verify::raw(clk);
    // This image accepts one command per boot and reboots on completion.
    pio_sm_claim(pio2, 0);
    dma_channel_claim(channel);
    pio2->instr_mem[0] = pio_encode_in(pio_pins, 4);
    auto sm = pio_get_default_sm_config();
    sm_config_set_in_pins(&sm, clk);
    sm_config_set_wrap(&sm, 0, 0);
    sm_config_set_clkdiv(&sm, 10);
    sm_config_set_in_shift(&sm, true, true, 32);
    sm_config_set_fifo_join(&sm, PIO_FIFO_JOIN_RX);
    pio_sm_init(pio2, 0, 0, &sm);
    auto cfg = dma_channel_get_default_config(channel);
    channel_config_set_dreq(&cfg, pio_get_dreq(pio2, 0, false));
    channel_config_set_read_increment(&cfg, false);
    channel_config_set_write_increment(&cfg, true);
    dma_channel_configure(channel, &cfg, samples, &pio2->rxf[0], 4096, true);
    pio_sm_set_enabled(pio2, 0, true);
    uint8_t idle[12], receive[22], tx[22];
    memset(idle, 255, sizeof idle);
    memset(tx, 255, sizeof tx);
    memcpy(tx, cmd, sizeof cmd);
    memset(receive, 255, sizeof receive);
    if (safe) {
        spi_write_blocking(spi1, idle, sizeof idle);
        gpio_put(cs, false);
        busy_wait_us_32(5);
        safe = !verify::raw(cs);
        if (safe)
            spi_write_read_blocking(spi1, tx, receive, sizeof tx);
        gpio_put(cs, true);
        busy_wait_us_32(5);
        safe = safe && verify::raw(cs);
        if (safe)
            spi_write_blocking(spi1, idle, 1);
    }
    dma_channel_wait_for_finish_blocking(channel);
    pio_sm_set_enabled(pio2, 0, false);
    spi_deinit(spi1);
    for (unsigned pin : {clk, mosi, miso})
        gpio_deinit(pin);
    gpio_set_dir(cs, false);
    unsigned pre = 0, post = 0, selected = 0, bad = 0, low = 0, seen = 0, previous = 0;
    for (auto word : samples) {
        for (int i = 0; i < 8; ++i, word >>= 4) {
            unsigned pads = word & 15;
            if (!(pads & 8)) {
                ++seen;
                if (!(pads & 4))
                    ++low;
            }
            if (!(previous & 1) && (pads & 1)) {
                if (pads & 8) {
                    if (!selected)
                        ++pre;
                    else
                        ++post;
                } else {
                    if (selected >= sizeof(tx) * 8 ||
                        ((pads >> 1) & 1) != ((tx[selected / 8] >> (7 - selected % 8)) & 1))
                        ++bad;
                    ++selected;
                }
            }
            previous = pads;
        }
    }
    unsigned r = 255;
    for (unsigned i = sizeof cmd; i < sizeof receive; ++i)
        if (receive[i] < 128) {
            r = receive[i];
            break;
        }
    snprintf(out, cap, "SD reset hz=%u safe=%u clocks=%u/%u/%u tx_bad=%u miso_low=%u/%u r1=%02x", hz, safe,
             pre, selected, post, bad, low, seen, r);
}
} // namespace card
