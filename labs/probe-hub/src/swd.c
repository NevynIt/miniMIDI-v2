/*
 * The MIT License (MIT)
 *
 * Copyright (c) 2021 Raspberry Pi (Trading) Ltd.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 */

// Adapted from debugprobe v2.3.1 probe.c and probe.pio.
// Keep one program resident. Always stop, disconnect pads and empty both
// FIFOs before changing any pin mapping.
#include "hardware/pio.h"
#include "probe.pio.h"
#include "DAP_config.h"
#include "DAP.h"
#include "pins.h"
#include <string.h>

extern bool hub_interrupted(void);
static unsigned offset, slot;
static bool running, failed, manual_pins;
static uint32_t start;
enum { SM = 0, MAX_COMMAND_US = 18000 };

void swd_setup(void) {
    pio_sm_claim(pio0, SM);
    offset = pio_add_program(pio0, &probe_program);
    DAP_Setup();
}
void swd_start(unsigned s) {
    start = time_us_32();
    failed = false;
    slot = s;
}
bool swd_expired(void) {
    if (!running || failed || hub_interrupted() || time_us_32() - start > MAX_COMMAND_US) {
        failed = true;
        DAP_TransferAbort = 1;
    }
    return failed;
}
static void floating(unsigned n) {
    gpio_set_dir(n, GPIO_IN);
    gpio_set_function(n, GPIO_FUNC_SIO);
    gpio_disable_pulls(n);
}
static void run_line(unsigned s, bool release) {
    if (!s || s > HUB_PORTS || !(RUN_MASK & BIT_PIN(s - 1)))
        return;
    unsigned n = pins[s - 1].run;
    gpio_put(n, 0);
    gpio_set_dir(n, release ? GPIO_IN : GPIO_OUT);
}
void probe_assert_reset(bool release) { run_line(slot, release); }
int probe_reset_level(void) {
    return slot && (RUN_MASK & BIT_PIN(slot - 1)) ? gpio_get(pins[slot - 1].run) : 1;
}
void probe_deinit(void) {
    if (!running)
        return;
    pio_sm_set_enabled(pio0, SM, false);
    const Pins p = pins[slot - 1];
    floating(p.clk);
    floating(p.dio);
    run_line(slot, true);
    pio_sm_clear_fifos(pio0, SM);
    pio_sm_restart(pio0, SM);
    cached_delay = 0;
    manual_pins = false;
    running = false;
}
void swd_release(void) {
    probe_deinit();
    slot = 0;
    DAP_TransferAbort = 0;
    DAP_Setup();
    cached_delay = 0;
}
void probe_set_swclk_freq(unsigned khz) {
    if (!khz)
        khz = 1;
    if (khz > 24000)
        khz = 24000;
    unsigned div = (clock_get_hz(clk_sys) / 1000 + 4 * khz - 1) / (4 * khz);
    pio_sm_set_clkdiv_int_frac(pio0, SM, div, 0);
}
void probe_init(void) {
    if (running || !slot || slot > HUB_PORTS)
        return;
    const Pins p = pins[slot - 1];
    pio_sm_config c = probe_program_get_default_config(offset);
    sm_config_set_sideset_pins(&c, p.clk);
    sm_config_set_out_pins(&c, p.dio, 1);
    sm_config_set_set_pins(&c, p.dio, 1);
    sm_config_set_in_pins(&c, p.dio);
    sm_config_set_out_shift(&c, true, false, 0);
    sm_config_set_in_shift(&c, true, false, 0);
    pio_sm_init(pio0, SM, offset + probe_offset_get_next_cmd, &c);
    // On bench slot B, starting a two-pin range at GP3 would include C's TX.
    const uint32_t mask = swd_mask(p);
    pio_sm_set_pins_with_mask(pio0, SM, BIT_PIN(p.dio), mask);
    pio_sm_set_pindirs_with_mask(pio0, SM, mask, mask);
    probe_set_swclk_freq(1000);
    pio_gpio_init(pio0, p.clk);
    pio_gpio_init(pio0, p.dio);
    gpio_pull_up(p.dio);
    pio_sm_set_enabled(pio0, SM, true);
    running = true;
}
static void push(uint32_t word) {
    if (manual_pins) {
        pio_sm_set_enabled(pio0, SM, true);
        manual_pins = false;
    }
    while (pio_sm_is_tx_fifo_full(pio0, SM))
        if (swd_expired())
            return;
    if (!failed)
        pio_sm_put(pio0, SM, word);
}
static uint32_t op(unsigned n, bool out, unsigned pc) {
    return ((n - 1) & 255u) | ((unsigned)out << 8) | ((offset + pc) << 9);
}
void probe_write_bits(unsigned n, uint32_t data) {
    push(op(n, true, probe_offset_write_cmd));
    push(data);
}
void probe_hiz_clocks(unsigned n) {
    push(op(n, false, probe_offset_turnaround_cmd));
    push(0);
}
uint32_t probe_read_bits(unsigned n) {
    push(op(n, false, probe_offset_read_cmd));
    while (pio_sm_is_rx_fifo_empty(pio0, SM))
        if (swd_expired())
            return 0;
    uint32_t val = pio_sm_get(pio0, SM);
    return n < 32 ? val >> (32 - n) : val;
}
static void idle(void) {
    if (manual_pins)
        return;
    const uint32_t stall = 1u << (PIO_FDEBUG_TXSTALL_LSB + SM);
    pio0->fdebug = stall;
    while (!(pio0->fdebug & stall))
        if (swd_expired())
            return;
}
void probe_read_mode(void) {
    push(op(0, false, probe_offset_get_next_cmd));
    idle();
}
void probe_write_mode(void) {
    push(op(0, true, probe_offset_get_next_cmd));
    idle();
}

#ifndef HUB_FOUR
// Configure the RP2040 multidrop debug port before programming the watchdog.
// SWD v2 dormant activation, TARGETSEL uses a five-clock undriven ack window.
static bool xfer(unsigned req, uint32_t *val) {
    for (unsigned n = 0; n < 64 && !swd_expired(); n++) {
        unsigned ack = SWD_Transfer(req, val);
        if (ack != DAP_TRANSFER_WAIT)
            return ack == DAP_TRANSFER_OK;
    }
    return false;
}
static bool wr(unsigned req, uint32_t val) { return xfer(req, &val); }
static bool mem_write(uint32_t addr, uint32_t val) {
    uint32_t ignored;
    return wr(0x05, addr) && wr(0x0d, val) && xfer(0x0e, &ignored);
}
static bool watchdog_reset(void) {
    const uint32_t dpid = 0x01002927u;
    probe_write_bits(32, ~0u);
    probe_write_bits(24, ~0u);
    probe_write_bits(16, 0xe3bc);
    probe_write_bits(8, 0xff);
    probe_write_bits(32, 0x6209f392);
    probe_write_bits(32, 0x86852d95);
    probe_write_bits(32, 0xe3ddafe9);
    probe_write_bits(32, 0x19bc0ea2);
    probe_write_bits(12, 0x1a0);
    probe_write_bits(32, ~0u);
    probe_write_bits(32, ~0u);
    probe_write_bits(8, 0);
    probe_write_bits(8, 0x99);
    probe_hiz_clocks(5);
    probe_write_bits(32, dpid);
    probe_write_bits(1, __builtin_parity(dpid));
    probe_write_bits(8, 0);
    uint32_t v = 0;
    if (!xfer(2, &v) || v != 0x0bc12477u || !wr(0, 0x1e) || !wr(8, 0) || !wr(4, 0x50000000))
        return false;
    for (unsigned n = 0; n < 64; n++) {
        if (!xfer(6, &v))
            return false;
        if ((v & 0xa0000000u) == 0xa0000000u)
            break;
    }
    if ((v & 0xa0000000u) != 0xa0000000u || !wr(1, 0x23000052))
        return false;
    // As in the SDK watchdog reboot path. Leave 10 ms for the write to finish.
    return mem_write(0x40058000, 0) && mem_write(0x4005801c, 0) && mem_write(0x40010008, 0x1fffc) &&
           mem_write(0x40058004, 20000) && mem_write(0x40058000, 0x40000000);
}
bool swd_reset(unsigned s, bool run) {
    if (run) {
        if (!(RUN_MASK & BIT_PIN(s - 1)))
            return false;
        run_line(s, false);
        busy_wait_us_32(500);
        run_line(s, true);
        return true;
    }
    swd_release();
    swd_start(s);
    probe_init();
    bool ok = watchdog_reset();
    idle();
    swd_release();
    return ok && !failed;
}

#else
// Never run RP2040-specific watchdog writes on an unidentified family.
bool swd_reset(unsigned s, bool run) {
    (void)s;
    (void)run;
    return false;
}
#endif

unsigned swd_command(const uint8_t *req, uint8_t *out) {
    if (req[0] == ID_DAP_SWJ_Pins) {
        const Pins p = pins[slot - 1];
        idle();
        if (failed)
            return 0;
        if (req[2] & 3) {
            // The stalled PULL side-sets SWCLK low on every cycle. Keep the
            // machine stopped until the next transfer so manual levels hold.
            uint32_t mask = (req[2] & 1 ? BIT_PIN(p.clk) : 0) | (req[2] & 2 ? BIT_PIN(p.dio) : 0);
            uint32_t value = (req[1] & 1 ? BIT_PIN(p.clk) : 0) | (req[1] & 2 ? BIT_PIN(p.dio) : 0);
            pio_sm_set_enabled(pio0, SM, false);
            manual_pins = true;
            pio_sm_set_pins_with_mask(pio0, SM, value, mask);
            pio_sm_set_pindirs_with_mask(pio0, SM, mask, mask);
        }
        if (req[2] & 0x80)
            run_line(slot, req[1] & 0x80);
        uint32_t wait = 0, t = time_us_32();
        memcpy(&wait, req + 3, 4);
        out[0] = req[0];
        do {
            out[1] = gpio_get(p.clk) | (gpio_get(p.dio) << 1) | (probe_reset_level() << 7);
            if (!((out[1] ^ req[1]) & req[2] & 0x83))
                break;
        } while (time_us_32() - t < wait && !swd_expired());
        return 2;
    }
    if (req[0] == ID_DAP_ResetTarget && (RUN_MASK & BIT_PIN(slot - 1))) {
        out[0] = req[0];
        out[1] = 0;
        out[2] = swd_reset(slot, true);
        return 3;
    }
    unsigned n = DAP_ProcessCommand(req, out) & 0xffff;
    if (running)
        idle();
    return failed ? 0 : n;
}
