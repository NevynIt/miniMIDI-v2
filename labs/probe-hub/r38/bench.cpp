// One SRAM program for the three probed YDs. Based on R37 bench.cpp,
// Stack Boot's SRAM launcher and Probe Hub's dedicated-wire transport.
#include "hardware/clocks.h"
#include "hardware/sync.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "schedule.hpp"
#include "transport.pio.h"
#include "release.pio.h"
#include "yd_bench.hpp"
#include <cstdio>

using namespace test38;

extern "C" {
char __uninitialized_ram(r38_uid)[17];
alignas(4) uint8_t sample38[Capture];
uint32_t listen38[3][N * 8];
}
namespace {
constexpr const char *ids[]{"5044187888936B1C", "50447350C057631C", "5044187858B16B0C"};
enum Take { Base, Pulse, Pad, Low, High, Starve, Late, Guard, Lockout, Missed, Halt, Reset, Count };
constexpr const char *labels[]{"base", "pulse", "pad",     "low",    "high", "starve",
                               "late", "guard", "lockout", "missed", "halt", "reset"};
constexpr unsigned Short = 3 * 16 + 2; // starve on frame index 3, channel 2
constexpr uint Outputs = (7u << 4) | (3u << 8);
Take mode;
unsigned board;
Schedule tx;
uint leader, follower, pulse, mirror, high, listener, trigger, guarded;
uint length, since, elapsed;
bool armed, done;
struct Snapshot {
    uint32_t ctrl, pad, active, status, pio, stalled, n[3], txleft, refill, local, clock, parked;
} view;

void reply(const char *text) {
    uart_puts(uart0, text);
    uart_puts(uart0, "\n");
}
uint oe(unsigned pin) { return (io_bank0_hw->io[pin].status >> 13) & 1u; }
uint audio() { return oe(18) | oe(19) << 1 | oe(20) << 2; }
void quiet() {
    // Drop the mux before stopping SMs. Clear stale directions before re-arm.
    for (unsigned pin : {4u, 5u, 6u, 8u, 9u}) {
        gpio_init(pin);
        gpio_pull_down(pin);
    }
    pio_set_sm_mask_enabled(pio1, 15, false);
    pio_set_sm_mask_enabled(pio0, 15, false);
    pio_sm_set_pindirs_with_mask(pio1, 0, 0, Outputs | 12u);
    for (unsigned i = 0; i < 8; ++i)
        dma_channel_abort(i);
    for (unsigned i = 0; i < 4; ++i) {
        pio_sm_clear_fifos(pio0, i);
        pio_sm_clear_fifos(pio1, i);
    }
    armed = false;
}
[[noreturn]] void reboot() {
    quiet();
    watchdog_reboot(0, 0, 20);
    while (true)
        tight_loop_contents();
}
void output(unsigned ch, uint sm, const uint32_t *p, unsigned n, bool start = true) {
    auto conf = dma_channel_get_default_config(ch);
    channel_config_set_dreq(&conf, pio_get_dreq(pio1, sm, true));
    dma_channel_configure(ch, &conf, &pio1->txf[sm], p, n, start);
}
void feed(PIO p, uint sm, uint32_t v) {
    pio_sm_put(p, sm, v);
    pio_sm_exec(p, sm, pio_encode_pull(false, true));
}
void setup_capture(bool refill) {
    // Read one byte directly from the PIO output directions, with the
    // synchronized clock and frame mirrors in the same register read.
    // A separate replay reads GPIO_STATUS[15:8] including OETOPAD.
    auto sample = dma_channel_get_default_config(0);
    channel_config_set_transfer_data_size(&sample, DMA_SIZE_8);
    channel_config_set_high_priority(&sample, true);
    channel_config_set_read_increment(&sample, false);
    channel_config_set_write_increment(&sample, true);
    const volatile void *src = &pio1->dbg_padoe;
    if (mode == Pad)
        src = reinterpret_cast<const volatile uint8_t *>(&io_bank0_hw->io[4 + board].status) + 1;
    dma_channel_configure(0, &sample, sample38, src, length, false);
    // Launch from PIO on FS, with no CPU involvement. For the late refill
    // stress case only, delay the remaining words by one channel on B.
    auto conf = dma_channel_get_default_config(1);
    channel_config_set_dreq(&conf, pio_get_dreq(pio0, 3, false));
    channel_config_set_read_increment(&conf, false);
    auto cfg = trigger_program_get_default_config(trigger);
    pio_sm_init(pio0, 3, trigger, &cfg);
    feed(pio0, 3, (Short + 1) * 16 - 1);
    pio_sm_exec(pio0, 3, pio_encode_mov(pio_y, pio_osr));
    feed(pio0, 3, refill ? 1u << 7 : 0);
    dma_channel_configure(1, &conf, &dma_hw->multi_channel_trigger, &pio0->rxf[3], refill ? 2 : 1, true);
    for (uint sm = 1; sm <= 2; ++sm) {
        cfg = mirror_program_get_default_config(mirror);
        sm_config_set_in_pins(&cfg, 7 + sm);
        sm_config_set_set_pins(&cfg, 1 + sm, 1);
        pio_sm_init(pio1, sm, mirror, &cfg);
    }
    // R37's input sampling on three separate data nets, including local.
    for (uint i = 0; i < 3; ++i) {
        cfg = listen_program_get_default_config(listener);
        sm_config_set_in_pins(&cfg, 4 + i);
        sm_config_set_in_shift(&cfg, false, true, 32);
        sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
        pio_sm_init(pio0, i, listener, &cfg);
        auto rx = dma_channel_get_default_config(2 + i);
        channel_config_set_read_increment(&rx, false);
        channel_config_set_write_increment(&rx, true);
        channel_config_set_dreq(&rx, pio_get_dreq(pio0, i, false));
        dma_channel_configure(2 + i, &rx, listen38[i], &pio0->rxf[i], N * 8, true);
    }
}
void arm(Take take) {
    quiet();
    done = false;
    mode = take;
    length = mode == Pad ? 40000 : (mode == High || mode == Low || mode == Reset ? 15000 : Capture);
    if (!tx.prepare(board) || audio())
        reboot();
    const bool fixed = mode == Base || mode == Reset;
    const bool shortTx = board == B && (mode == Starve || mode == Late || mode == Lockout);
    const bool protect = !fixed && mode != Late && mode != Pulse;
    const bool refill = shortTx && (mode == Late || mode == Lockout);
    // All SMs are stopped and all target pins released here.
    pio_clear_instruction_memory(pio1);
    leader = pio_add_program(pio1, &leader_program);
    follower = pio_add_program(pio1, &follower_program);
    mirror = pio_add_program(pio1, &mirror_program);
    high = pio_add_program(pio1, &high_program);
    if (protect)
        guarded = pio_add_program(pio1, &guarded_program);
    else
        pulse = pio_add_program(pio1, &pulse_program);
    if (mode == Reset && board == B)
        tx.data[1] = 0xffffffffu; // GP5 level witness while BCLK is low
    for (unsigned pin : {4u, 5u, 6u, 8u, 9u})
        pio_gpio_init(pio1, pin);
    // The marker bits must be invisible on the I2C header.
    for (unsigned pin : {2u, 3u})
        if (gpio_get_function(pin) == GPIO_FUNC_PIO1 || oe(pin))
            reboot();
    view = {};
    view.ctrl = io_bank0_hw->io[4 + board].ctrl;
    view.pad = pads_bank0_hw->io[4 + board];
    if (view.ctrl != GPIO_FUNC_PIO1 || (view.pad & PADS_BANK0_GPIO0_OD_BITS))
        reboot();
    setup_capture(refill);
    if (!fixed || board != A) {
        auto cfg = fixed     ? follower_program_get_default_config(follower)
                   : protect ? guarded_program_get_default_config(guarded)
                             : pulse_program_get_default_config(pulse);
        sm_config_set_out_pins(&cfg, 4 + board, 1);
        sm_config_set_set_pins(&cfg, 4 + board, 1);
        sm_config_set_sideset_pins(&cfg, 4 + board);
        sm_config_set_out_shift(&cfg, false, true, 32);
        sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
        const uint entry = guarded + ((mode == Missed && board == B) ? 0 : guarded_offset_normal);
        pio_sm_init(pio1, 0, fixed ? follower : protect ? entry : pulse, &cfg);
        output(5, 0, fixed ? tx.data : tx.pulses, fixed ? 8 * N : shortTx ? Short : 16 * N);
        if (refill)
            output(7, 0, tx.pulses + Short, 16 * N - Short, false);
    }
    if (board == A) {
        auto cfg =
            mode == High ? high_program_get_default_config(high) : leader_program_get_default_config(leader);
        sm_config_set_sideset_pins(&cfg, 8);
        // Only the baseline drives data from SM3. GP7 is unmuxed.
        sm_config_set_out_pins(&cfg, fixed ? 4 : 7, 1);
        sm_config_set_clkdiv(&cfg, clock_get_hz(clk_sys) / (Rate * 512.f));
        sm_config_set_out_shift(&cfg, false, mode != High, 32);
        sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
        pio_sm_set_pins_with_mask(pio1, 3, 0, Outputs);
        pio_sm_set_consecutive_pindirs(pio1, 3, 8, 2, true);
        if (fixed)
            pio_sm_set_consecutive_pindirs(pio1, 3, 4, 1, true);
        pio_sm_init(pio1, 3, mode == High ? high : leader, &cfg);
        if (mode == High) {
            pio_sm_exec(pio1, 3, pio_encode_set(pio_y, 31));
        } else {
            pio_sm_put(pio1, 3, 254);
            pio_sm_exec(pio1, 3, pio_encode_out(pio_y, 32));
            output(6, 3, tx.data, mode == Low || mode == Reset ? 1 : N * 8);
        }
    }
    pio0->fdebug = 0xffffffff;
    pio1->fdebug = 0xffffffff;
    since = time_us_32();
    armed = true;
    pio_set_sm_mask_enabled(pio0, 15, true);
    pio_set_sm_mask_enabled(pio1, fixed && board == A ? 6 : 7, true);
    if (board == A) {
        busy_wait_us_32(10);
        pio_sm_set_enabled(pio1, 3, true);
    }
}
unsigned left(unsigned n) { return dma_channel_hw_addr(n)->transfer_count; }
void step() {
    elapsed = time_us_32() - since;
    if (elapsed > 3500000) {
        quiet();
        return;
    }
    if (left(1) || left(0))
        return;
    if (!done) {
        // Wait for the final RX write, including the parallel pad replay.
        busy_wait_us_32(150);
        __dmb();
        view.active = oe(4 + board);
        view.status = io_bank0_hw->io[4 + board].status;
        view.pio = pio1->dbg_padoe;
        view.stalled = pio1->fdebug;
        for (unsigned i = 0; i < 3; ++i)
            view.n[i] = N * 8 - left(2 + i);
        view.txleft = left(5);
        view.refill = mode == Lockout || mode == Late ? left(7) : 0;
        view.parked = mode != Base && mode != Reset && mode != Late && mode != Pulse &&
                      pio_sm_get_pc(pio1, 0) == guarded + guarded_offset_park;
        view.local = audio();
        view.clock = (gpio_get_all() >> 4) & 0x3f;
        done = true;
    }
    // Preserve the clock level until the host requests release or timeout.
    // Shutting down the clock on one follower's sample-complete would
    // introduce another edge in the stuck-high test.
}
void command(const char *s) {
    char out[370];
    if (!strcmp(s, "info"))
        snprintf(out, sizeof out, "R38 idle %c %s hz=%u", 'A' + board, r38_uid,
                 unsigned(clock_get_hz(clk_sys)));
    else if (!strcmp(s, "stats") && done)
        snprintf(out, sizeof out,
                 "R38 %c %s size=%u accepted=%u stale=%u ctrl=%u pad=%u oe=%u status=%u pio=%u stall=%u "
                 "rx0=%u rx1=%u rx2=%u tx=%u refill=%u audio=%u lines=%u parked=%u",
                 'A' + board, labels[mode], length, tx.accepted, tx.stale, view.ctrl, view.pad, view.active,
                 view.status, view.pio, view.stalled, view.n[0], view.n[1], view.n[2], view.txleft,
                 view.refill, view.local, view.clock, view.parked);
    else if (!armed && !strncmp(s, "R38-", 4)) {
        for (unsigned i = 0; i < Count; ++i)
            if (!strcmp(s + 4, labels[i])) {
                reply("ARM");
                uart_tx_wait_blocking(uart0);
                arm(Take(i));
                return;
            }
        return reply("REJECT");
    } else
        return reply("REJECT");
    reply(out);
}
} // namespace
int main() {
    timer_hw->dbgpause = 0;
    set_sys_clock_khz(120000, true);
    for (unsigned pin : {26u, 27u}) {
        gpio_init(pin);
        gpio_pull_up(pin);
    }
    busy_wait_ms(1);
    const auto first = gpio_get_all();
    busy_wait_ms(1);
    auto code = yd::identify(first, gpio_get_all());
    auto role = yd::roles[code];
    board = role.tx_lane;
    if (board >= 3 || memcmp(ids[board], r38_uid, 17)) {
        watchdog_reboot(0, 0, 0);
        while (true)
            tight_loop_contents();
    }
    uart_init(uart0, 115200);
    gpio_pull_up(yd::uart_rx);
    gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
    gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
    for (unsigned i = 0; i < 8; ++i)
        dma_channel_claim(i);
    quiet();
    listener = pio_add_program(pio0, &listen_program);
    trigger = pio_add_program(pio0, &trigger_program);
    char id[70], line[24];
    snprintf(id, sizeof id, "YD role=%c id=%u uid=%s", role.name, code, r38_uid);
    unsigned n = 0;
    watchdog_enable(2500, false);
    const auto boot = time_us_64();
    while (time_us_64() - boot < 240000000) {
        watchdog_update();
        if (armed && !done)
            step();
        if (armed && time_us_32() - since > 3500000)
            quiet();
        if (!uart_is_readable(uart0))
            continue;
        char c = uart_getc(uart0);
        if (c == '!') {
            quiet();
            n = 0;
            reply(oe(4) || oe(5) || oe(6) || oe(8) || oe(9) || audio() ? "DRIVEN" : "IDLE");
        } else if (c == '?') {
            reply(id);
            n = 0;
        } else if (c == '\n') {
            line[n] = 0;
            if (n)
                command(line);
            n = 0;
        } else if (c >= ' ' && c <= '~' && n < sizeof line - 1)
            line[n++] = c;
        else
            n = 0;
    }
    reboot();
}
