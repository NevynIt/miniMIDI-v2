#pragma once
// One owner per instance. No global GPIO setup, no USB, no IRQ registration.
// PIO1 and channels 0..3 reserved by init(). Delta only claims RX1, DMA1.
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "pico/time.h"
#include "r9.pio.h"
#include "ring.hpp"

namespace r120 {
enum class End { Idle, Running, Complete, Abort, NoClock, Overrun, Unsafe, PioFault, Busy };
template <Role Local> class Bus {
    static constexpr bool passive = Local == Role::D;
    static constexpr bool leader = Local == Role::A;
    static constexpr unsigned lanes = passive ? 1 : 3;
    static constexpr unsigned active = passive ? 2 : 15;
    static constexpr unsigned dir = leader ? (1u << 4 | 3u << 8) : 0;
    static constexpr unsigned first = passive ? 1 : 0;
    static constexpr unsigned last = lanes;
    // Keep input-only pins out of other modules. GP7 is open.
    static constexpr unsigned pins = (passive ? 1u << 4 : 7u << 4) | (3u << 8);
    Ring rings[last - first + 1];
    Wire rx[lanes], staging;
    unsigned listen = 0, drive = 0;
    unsigned returned = 0;
    bool allocated = false;
    uint32_t count = 0, total = 0, armedAt = 0, progress = 0, polled = 0;
    static PIO io() { return pio1; }
    Ring &ring(unsigned i) { return rings[i - first]; }
    uint32_t words(unsigned sm) const { return count - dma_channel_hw_addr(sm)->transfer_count; }
    // Call once after claiming resources. Rebuild SM state on every start.
    void receiver(unsigned sm) {
        // Alpha sees the follower's data after a round trip over the panel.
        const unsigned offset = leader && sm == 2 ? returned : listen;
        auto cfg = r9_listen_program_get_default_config(offset);
        sm_config_set_in_pins(&cfg, sm + 3);
        sm_config_set_in_shift(&cfg, false, true, 32);
        sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
        pio_sm_init(io(), sm, offset, &cfg);
        auto ch = dma_channel_get_default_config(sm);
        channel_config_set_transfer_data_size(&ch, DMA_SIZE_32);
        channel_config_set_read_increment(&ch, false);
        channel_config_set_write_increment(&ch, true);
        channel_config_set_ring(&ch, true, Ring::Bits);
        channel_config_set_dreq(&ch, pio_get_dreq(io(), sm, false));
        dma_channel_configure(sm, &ch, ring(sm).words, &io()->rxf[sm], count, false);
    }
    void transmitter() {
        auto cfg = leader ? r9_lead_program_get_default_config(drive)
                          : r9_follow_program_get_default_config(drive);
        sm_config_set_out_pins(&cfg, pin(Local), 1);
        sm_config_set_set_pins(&cfg, pin(Local), 1);
        sm_config_set_out_shift(&cfg, false, true, 32);
        sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
        if constexpr (leader) {
            sm_config_set_sideset_pins(&cfg, 8);
            // 120 MHz / (4+226/256) / 2 = 12.288 MHz.
            sm_config_set_clkdiv_int_frac8(&cfg, 4, 226);
        }
        pio_sm_init(io(), 0, drive, &cfg);
        pio_sm_set_pins_with_mask(io(), 0, 0, pins);
        pio_sm_set_pindirs_with_mask(io(), 0, dir, pins);
        if constexpr (leader) {
            pio_sm_put(io(), 0, 254);
            pio_sm_exec(io(), 0, pio_encode_out(pio_y, 32));
        }
        auto ch = dma_channel_get_default_config(0);
        channel_config_set_transfer_data_size(&ch, DMA_SIZE_32);
        channel_config_set_read_increment(&ch, true);
        channel_config_set_write_increment(&ch, false);
        channel_config_set_ring(&ch, false, Ring::Bits);
        channel_config_set_dreq(&ch, pio_get_dreq(io(), 0, true));
        dma_channel_configure(0, &ch, &io()->txf[0], ring(0).words, count, false);
    }
    static void releasePins() {
        for (unsigned gp = 4; gp <= 9; ++gp)
            if (pins & (1u << gp)) {
                gpio_set_dir(gp, GPIO_IN);
                gpio_set_function(gp, GPIO_FUNC_SIO);
                gpio_disable_pulls(gp);
            }
    }
    static uint32_t faults() {
        return io()->fdebug &
               ((active << PIO_FDEBUG_RXSTALL_LSB) | (active << PIO_FDEBUG_TXSTALL_LSB) |
                (active << PIO_FDEBUG_RXUNDER_LSB) | (active << PIO_FDEBUG_TXOVER_LSB));
    }

  public:
    Timing timing{};
    End state = End::Idle;
    bool running() const { return state == End::Running; }
    // Optional independent GP5 phase for R9. No change to GP4, GP6 or clocks.
    bool setCharliePhase(unsigned ticks) {
        if (!leader || running() || returned == listen || ticks < 2 || ticks > 5)
            return false;
        io()->instr_mem[returned + 2] = pio_encode_wait_gpio(true, 8) | pio_encode_delay(ticks - 1);
        return true;
    }
    bool init(bool separateCharlie = false) {
        if (allocated || clock_get_hz(clk_sys) != 120000000)
            return false;
        for (unsigned i = first; i <= last; ++i)
            if (pio_sm_is_claimed(io(), i) || dma_channel_is_claimed(i))
                return false;
        if (!pio_can_add_program(io(), &r9_listen_program))
            return false;
        listen = pio_add_program(io(), &r9_listen_program);
        if constexpr (!passive) {
            const auto *program = leader ? &r9_lead_program : &r9_follow_program;
            if (!pio_can_add_program(io(), program)) {
                pio_remove_program(io(), &r9_listen_program, listen);
                return false;
            }
            drive = pio_add_program(io(), program);
        }
        returned = listen;
        if (leader && separateCharlie) {
            if (!pio_can_add_program(io(), &r9_listen_program)) {
                pio_remove_program(io(), &r9_lead_program, drive);
                pio_remove_program(io(), &r9_listen_program, listen);
                return false;
            }
            returned = pio_add_program(io(), &r9_listen_program);
            setCharliePhase(4);
        }
        pio_claim_sm_mask(io(), active);
        dma_claim_mask(active);
        allocated = true;
        return true;
    }

    // Prepare unused positions and the first Hop transmissions before DMA.
    // Start C/B before A. The passive role has no TX or pin-direction program.
    template <class Prepare> bool arm(uint32_t blocks, Prepare prepare) {
        if (!allocated || running() || state == End::Busy || !blocks || blocks > MaxBlocks ||
            clock_get_hz(clk_sys) != 120000000)
            return false;
        timing = {};
        total = blocks;
        count = transfers(blocks);
        pio_set_sm_mask_enabled(io(), active, false);
        for (unsigned i = first; i <= last; ++i)
            std::memset(ring(i).words, 0, sizeof(Ring));
        if constexpr (!passive) {
            for (unsigned k = 0; k < Hop; ++k) {
                prepare(k, staging);
                ring(0).write(k, staging);
            }
            transmitter();
        }
        for (unsigned i = 1; i <= lanes; ++i)
            receiver(i);
        // Tie floating startup clocks down until Alpha supplies the first FS.
        for (unsigned gp = 4; gp <= 9; ++gp)
            if (pins & (1u << gp)) {
                gpio_pull_down(gp);
                pio_gpio_init(io(), gp);
            }
        io()->fdebug = faults();
        __dmb();
        dma_start_channel_mask(active);
        pio_set_sm_mask_enabled(io(), active & ~1u, true);
        busy_wait_us_32(5);
        armedAt = progress = polled = time_us_32();
        state = End::Running;
        if constexpr (!passive)
            pio_sm_set_enabled(io(), 0, true);
        return true;
    }

    void stop(End reason = End::Abort) {
        if (!running())
            return;
        pio_set_sm_mask_enabled(io(), active, false);
        releasePins();
        timing.flags |= faults();
        state = reason;
        // E5. Disable unchained DMA before abort, bound cleanup after release.
        for (unsigned i = first; i <= last; ++i)
            hw_clear_bits(&dma_channel_hw_addr(i)->al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
        dma_hw->abort = active;
        const auto start = time_us_32();
        for (unsigned i = first; i <= last; ++i) {
            while (dma_channel_is_busy(i))
                if (time_us_32() - start > 200) {
                    state = End::Busy;
                    return;
                }
            dma_channel_acknowledge_irq0(i);
            pio_sm_clear_fifos(io(), i);
            pio_sm_restart(io(), i);
        }
    }

    // Dispatch once after ALL required lanes have a stable completed block.
    // callback(k, A, B, C, tx) fills k+3. D gets only A and null tx.
    template <class Callback> void poll(Callback &&callback) {
        if (!running())
            return;
        const uint32_t start = time_us_32(), k = timing.blocks;
        if (k && start - polled > timing.maxPoll)
            timing.maxPoll = start - polled;
        polled = start;
        if (start - progress > (k ? 8000u : 15000000u) ||
            start - armedAt > total * 1000u + 16000000u)
            return stop(End::NoClock);
        if (faults())
            return stop(End::PioFault);
        uint32_t lo = words(1), hi = lo;
        for (unsigned i = 2; i <= lanes; ++i) {
            const uint32_t n = words(i);
            if (n < lo)
                lo = n;
            if (n > hi)
                hi = n;
        }
        if (k == total) {
            if (lo >= (total + Tail - 1) * BlockWords)
                stop(End::Complete);
            return;
        }
        if (Ring::stale(k, hi))
            return stop(End::Overrun);
        if (lo < (k + 1) * BlockWords)
            return;
        __dmb();
        for (unsigned i = 1; i <= lanes; ++i)
            ring(i).read(k, rx[i - 1]);
        __dmb();
        for (unsigned i = 1; i <= lanes; ++i)
            if (Ring::stale(k, words(i)))
                return stop(End::Overrun);
        if (!k)
            timing.firstUs = start;
        timing.lastUs = progress = start;
        if constexpr (passive) {
            callback(k, rx, nullptr, nullptr, nullptr);
        } else {
            callback(k, &rx[0], &rx[2], &rx[1], &staging);
            const uint32_t target = k + Hop;
            const auto irq = save_and_disable_interrupts();
            const uint32_t before = time_us_32();
            const bool publish = Ring::safe(target, words(0));
            if (publish) {
                ring(0).write(target, staging);
                __dmb();
            } else
                ++timing.late;
            const bool unsafe = publish && words(0) >= target * BlockWords;
            const uint32_t elapsed = time_us_32() - before;
            restore_interrupts(irq);
            if (elapsed > timing.maxCopy)
                timing.maxCopy = elapsed;
            if (unsafe)
                return stop(End::Unsafe);
        }
        timing.observe(hi - k * BlockWords - BlockWords, hi - lo, time_us_32() - start);
        if (k + 1 == total && !leader)
            stop(End::Complete);
    }
};
} // namespace r120
