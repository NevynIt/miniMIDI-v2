#pragma once
#include "hardware/dma.h"
#include "hardware/structs/xip.h"

// Two read-only sources. The transfer target is always a dedicated SRAM word.
// The 32 KiB XIP window is within the verified, installed R33 application.
struct Traffic {
    static constexpr unsigned words = 1u << 25;
    uint32_t sink[2]{}, moved[2]{};
    unsigned hits{}, accesses{}, mask{};

    void start(unsigned mix) {
        mask = mix;
        for (unsigned i = 0; i < 2; ++i) {
            if (!(mix & (1u << i)))
                continue;
            dma_timer_claim(i);
            dma_channel_claim(i);
            dma_timer_set_fraction(i, 1, i == 0 ? 128 : 512);
            auto cfg = dma_channel_get_default_config(i);
            channel_config_set_transfer_data_size(&cfg, DMA_SIZE_32);
            channel_config_set_ring(&cfg, false, 15);
            channel_config_set_read_increment(&cfg, true);
            channel_config_set_write_increment(&cfg, false);
            channel_config_set_dreq(&cfg, dma_get_timer_dreq(i));
            const void *src = reinterpret_cast<const void *>(i == 0 ? SRAM_BASE : XIP_BASE);
            dma_channel_configure(i, &cfg, &sink[i], src, words, false);
        }
        xip_ctrl_hw->ctr_acc = 0;
        xip_ctrl_hw->ctr_hit = 0;
        if (mask)
            dma_start_channel_mask(mask);
    }
    void stop() {
        accesses = xip_ctrl_hw->ctr_acc;
        hits = xip_ctrl_hw->ctr_hit;
        for (unsigned i = 0; i < 2; ++i) {
            if (!(mask & (1u << i)))
                continue;
            moved[i] = words - dma_hw->ch[i].transfer_count;
            dma_channel_abort(i);
            dma_channel_cleanup(i);
            dma_channel_unclaim(i);
            dma_timer_unclaim(i);
        }
    }
};
