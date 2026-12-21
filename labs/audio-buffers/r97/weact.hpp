#pragma once
#include "speaker.hpp"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "mono.pio.h"

namespace r97 {
static_assert(std::atomic<uint32_t>::is_always_lock_free);
struct WeAct {
    static constexpr unsigned sm = 0, dma = 8, flag = 4;
    static constexpr unsigned bclk = 18, ws = 19, data = 20;
    static constexpr unsigned forceLow = GPIO_OVERRIDE_LOW << IO_BANK0_GPIO0_CTRL_OUTOVER_LSB;
    unsigned entry = 0;

    // Only the owner's own DMA handler can interrupt the banks. Core 0
    // touches only the hardware pin override and the atomic Panic epoch.
    struct Guard {
        uint32_t previous = save_and_disable_interrupts();
        ~Guard() { restore_interrupts(previous); }
    };

    static void clamp() { hw_set_bits(&io_bank0_hw->io[data].ctrl, forceLow); }

    static bool takeGap() {
        if (!pio_interrupt_get(pio2, flag))
            return false;
        pio_interrupt_clear(pio2, flag);
        return true;
    }

    static void abort() {
        clamp();
        dma_channel_set_irq1_enabled(dma, false);
        pio_sm_set_enabled(pio2, sm, false);
        // RP2350-E5. Clear EN on the unchained channel before requesting abort.
        hw_clear_bits(&dma_channel_hw_addr(dma)->al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
        dma_hw->abort = 1u << dma; // request only; never wait for BUSY here
        pio_sm_restart(pio2, sm);
        pio_sm_clear_fifos(pio2, sm);
    }

    static bool idle() { return !dma_channel_is_busy(dma); }

    void reset() const {
        // A final bus write may have arrived after the first FIFO flush.
        dma_channel_acknowledge_irq1(dma);
        pio_sm_clear_fifos(pio2, sm);
        pio_sm_restart(pio2, sm);
        pio_sm_clkdiv_restart(pio2, sm);
        pio_sm_exec(pio2, sm, pio_encode_mov(pio_osr, pio_null));
        pio_sm_exec(pio2, sm, pio_encode_mov(pio_isr, pio_null));
        pio_sm_exec(pio2, sm, pio_encode_set(pio_x, 0));
        pio_sm_exec(pio2, sm, pio_encode_set(pio_y, 0));
        pio_sm_set_pins_with_mask(pio2, sm, 0, 7u << bclk);
        pio_sm_exec(pio2, sm, pio_encode_jmp(entry));
    }

    static void send(const uint32_t *words, unsigned count = Frames) {
        __dmb();
        dma_channel_set_read_addr(dma, words, false);
        dma_channel_set_trans_count(dma, count, true);
    }

    static void prime(const uint32_t *zero) {
        // Put the first zero in the empty FIFO before the first PULL.
        pio_sm_put(pio2, sm, 0);
        dma_channel_acknowledge_irq1(dma);
        dma_channel_set_irq1_enabled(dma, true);
        hw_set_bits(&dma_channel_hw_addr(dma)->al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
        send(zero + 1, Frames - 1);
        hw_clear_bits(&io_bank0_hw->io[data].ctrl, forceLow);
        pio_sm_set_enabled(pio2, sm, true);
    }
};

inline WeAct pins;
inline Speaker<WeAct> speaker(pins);

inline void dmaDone() {
    if (dma_channel_get_irq1_status(WeAct::dma)) {
        dma_channel_acknowledge_irq1(WeAct::dma);
        if (WeAct::idle())
            speaker.complete();
    }
}

// Call at startup on core 0 before launching core 1 or starting USB.
inline void holdLow() {
    gpio_init(WeAct::data);
    gpio_put(WeAct::data, false);
    gpio_set_dir(WeAct::data, GPIO_OUT);
}

// Once on core 1. Reserve PIO2 SM0 and flag 4, DMA8 / IRQ1. The USB host
// keeps PIO0/1 and DMA7. GP21 and GP22 are never touched here.
// By default even a Play drives only the internal PIO shifter. GP20 stays
// SIO low and neither clock pin is routed. Opt in only on a verified bench.
enum class ClockPins { Isolated, Verified };
inline bool init(ClockPins wiring = ClockPins::Isolated) {
    constexpr unsigned sm = WeAct::sm, dma = WeAct::dma;
    if (clock_get_hz(clk_sys) != 120000000 || pio_sm_is_claimed(pio2, sm) ||
        dma_channel_is_claimed(dma) || !pio_can_add_program(pio2, &r97_mono_program))
        return false;
    pio_sm_claim(pio2, sm);
    dma_channel_claim(dma);
    const auto offset = pio_add_program(pio2, &r97_mono_program);
    pins.entry = offset + r97_mono_offset_prime;
    auto config = r97_mono_program_get_default_config(offset);
    sm_config_set_sideset_pins(&config, WeAct::bclk);
    sm_config_set_out_pins(&config, WeAct::data, 1);
    sm_config_set_out_shift(&config, false, false, 32);
    sm_config_set_fifo_join(&config, PIO_FIFO_JOIN_TX);
    sm_config_set_mov_status(&config, STATUS_TX_LESSTHAN, 1);
    // 120 MHz / (9 + 196/256) / (64 bits * 4 cycles) = 48 kHz.
    sm_config_set_clkdiv_int_frac8(&config, 9, 196);
    if (pio_sm_init(pio2, sm, pins.entry, &config) != PICO_OK)
        return false;
    pins.reset();
    pio_interrupt_clear(pio2, WeAct::flag);
    if (wiring == ClockPins::Verified) {
        if (pio_sm_set_consecutive_pindirs(pio2, sm, WeAct::bclk, 3, true) != PICO_OK)
            return false;
        for (unsigned pin = WeAct::bclk; pin <= WeAct::data; ++pin)
            pio_gpio_init(pio2, pin);
    }
    WeAct::clamp();
    auto channel = dma_channel_get_default_config(dma);
    channel_config_set_transfer_data_size(&channel, DMA_SIZE_32);
    channel_config_set_dreq(&channel, pio_get_dreq(pio2, sm, true));
    channel_config_set_read_increment(&channel, true);
    channel_config_set_write_increment(&channel, false);
    dma_channel_configure(dma, &channel, &pio2->txf[sm], nullptr, 0, false);
    irq_add_shared_handler(DMA_IRQ_1, dmaDone, PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
    irq_set_enabled(DMA_IRQ_1, true);
    return true;
}
} // namespace r97
