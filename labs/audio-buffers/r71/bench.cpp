// R71, derived from R67 c9f0fbe7274e and R38 3a5842d90eb6,
// Stack Boot's SRAM launcher and Probe Hub's dedicated-wire transport.
#include "hardware/clocks.h"
#include "hardware/sync.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "pair.hpp"
#include "scope.pio.h"
#include "transport.pio.h"
#include "guard.pio.h"
#include "yd_bench.hpp"
#include <cstdio>

using namespace rot;

extern "C" {
char __uninitialized_ram(r71_uid)[17];

alignas(4) uint8_t trace71[Bytes];
}
namespace {
constexpr const char *ids[]{"5044187888936B1C", "50447350C057631C", "5044187858B16B0C"};

constexpr uint Outputs = (7u << 4) | (3u << 8);

unsigned board, since, trigger, park, scope_entry, clock_entry, high_entry;
bool armed, done;
bool load_next;
uint32_t traffic = 0x52a572ab, sink;
Flight queue;
Setup shot;
uint32_t clock_pad, stop_mask = 1;
char active[24];
struct Record {
    unsigned count, status, stall, oe, clock, remaining, finish, hash, position, parked, tx, traffic;
} snap;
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
    pio_sm_set_pindirs_with_mask(pio0, 0, 0, Outputs);
    for (unsigned i = 0; i < 9; ++i)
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
unsigned left(unsigned n) { return dma_channel_hw_addr(n)->transfer_count; }
unsigned data_oe() { return oe(4) | (oe(5) << 1) | (oe(6) << 2); }
unsigned clock_oe() { return oe(8) | (oe(9) << 1); }

// Only A can select this path. Its PIO0 SM2 is independent of SM0's sampler
// and leaves PIO1's full 32 slots for the R67 matcher and clock mirrors.
void clocks() {
    const bool high = shot.test.take == High;
    auto cfg =
        high ? high_program_get_default_config(high_entry) : leader_program_get_default_config(clock_entry);
    sm_config_set_sideset_pins(&cfg, 8);
    sm_config_set_out_pins(&cfg, 7, 1); // GP7 never muxed or enabled
    sm_config_set_clkdiv(&cfg, clock_get_hz(clk_sys) / (Rate * 512.f));
    sm_config_set_out_shift(&cfg, false, !high, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
    pio_sm_set_pins_with_mask(pio0, 2, 0, 3u << 8);
    pio_sm_set_consecutive_pindirs(pio0, 2, 8, 2, true);
    pio_sm_init(pio0, 2, high ? high_entry : clock_entry, &cfg);
    if (high) {
        feed(pio0, 2, 127);
        pio_sm_exec(pio0, 2, pio_encode_mov(pio_y, pio_osr));
    } else {
        pio_sm_put(pio0, 2, 254);
        pio_sm_exec(pio0, 2, pio_encode_out(pio_y, 32));
        auto d = dma_channel_get_default_config(6);
        channel_config_set_dreq(&d, pio_get_dreq(pio0, 2, true));
        channel_config_set_read_increment(&d, false);
        dma_channel_configure(6, &d, &pio0->txf[2], &clock_pad, shot.stalled() ? 4 : 8 * Len, true);
    }
    for (unsigned pin : {8u, 9u})
        pio_gpio_init(pio0, pin);
}

void observe() {
    auto cfg = scope_program_get_default_config(scope_entry);
    sm_config_set_in_pins(&cfg, 4);
    sm_config_set_in_shift(&cfg, false, true, 30);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
    pio_sm_init(pio0, 0, scope_entry, &cfg);
    // At end stop SM0 alone. The eight-word RX FIFO gives DMA 40 clocks.
    // A sticky RXSTALL is fatal even if the transfer count was satisfied.
    auto stop = dma_channel_get_default_config(1);
    dma_channel_configure(1, &stop, &hw_clear_alias(pio0)->ctrl, &stop_mask, 1, false);
    auto sample = dma_channel_get_default_config(0);
    channel_config_set_high_priority(&sample, true);
    channel_config_set_read_increment(&sample, false);
    channel_config_set_write_increment(&sample, true);
    channel_config_set_dreq(&sample, pio_get_dreq(pio0, 0, false));
    channel_config_set_chain_to(&sample, 1);
    dma_channel_configure(0, &sample, trace71, &pio0->rxf[0], CaptureWords, true);
}
void send_pairs() {
    auto mirror = pio_add_program(pio1, &mirror_program);
    const bool exact = shot.numbered(board);
    auto addr = pio_add_program(pio1, exact ? &numbered_program : &guarded_program);
    // R67 needed an extra tick for A's GP6 return. R72 reverses the
    // number source too, so apply the same phase to A's C header check.
    if (exact && board == A && shot.x == C)
        pio1->instr_mem[addr + numbered_offset_header] =
            pio_encode_wait_gpio(true, 8) | pio_encode_delay(3);
    if (exact) {
        // After the last header fall the comparison and counter fetch
        // reach WAIT HIGH eight ticks later, sometimes missing bit 32.
        // Spend five ticks in the blank word. Start counting at bit 33
        // instead, with six complete waits before bit 39. Data stays at 40.
        pio1->instr_mem[addr + numbered_offset_data] = pio_encode_set(pio_y, 5) | pio_encode_delay(5);
    }
    park = addr + (exact ? numbered_offset_park : guarded_offset_park);
    auto cfg = exact ? numbered_program_get_default_config(addr) : guarded_program_get_default_config(addr);
    sm_config_set_out_pins(&cfg, 4 + board, 1);
    sm_config_set_sideset_pins(&cfg, 4 + board);
    sm_config_set_in_pins(&cfg, 4 + shot.x);
    sm_config_set_in_shift(&cfg, false, false, 32);
    sm_config_set_out_shift(&cfg, false, true, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
    auto normal = exact ? numbered_offset_normal : guarded_offset_normal;
    pio_sm_init(pio1, 0, addr + (shot.skip(board) ? 0 : normal), &cfg);
    pio_gpio_init(pio1, 4 + board);
    shot.prepare(board, queue);
    output(5, 0, queue.pulses, shot.count(board));

    // R67 local enable witness. GP2/GP3 are internal PIO directions only.
    for (unsigned sm = 1; sm <= 2; ++sm) {
        cfg = mirror_program_get_default_config(mirror);
        sm_config_set_in_pins(&cfg, 7 + sm);
        sm_config_set_set_pins(&cfg, 1 + sm, 1);
        pio_sm_init(pio1, sm, mirror, &cfg);
    }
    auto sample = dma_channel_get_default_config(0);
    channel_config_set_transfer_data_size(&sample, DMA_SIZE_8);
    channel_config_set_high_priority(&sample, true);
    channel_config_set_read_increment(&sample, false);
    channel_config_set_write_increment(&sample, true);
    dma_channel_configure(0, &sample, trace71, &pio1->dbg_padoe, Bytes, false);
    cfg = trigger_program_get_default_config(trigger);
    sm_config_set_jmp_pin(&cfg, 8);
    pio_sm_init(pio0, 3, trigger, &cfg);
    feed(pio0, 3, pio_encode_jmp(park));
    auto d = dma_channel_get_default_config(8);
    channel_config_set_dreq(&d, pio_get_dreq(pio0, 3, false));
    channel_config_set_read_increment(&d, false);
    dma_channel_configure(8, &d, &pio1->sm[0].instr, &pio0->rxf[3], 1, false);
    dma_channel_configure(1, &d, &dma_hw->multi_channel_trigger, &pio0->rxf[3], 1, true);
}
void arm() {
    quiet();
    done = false;
    snap = {};
    if (audio() || data_oe() || clock_oe())
        reboot();
    for (unsigned pin : {2u, 3u, 7u})
        if (gpio_get_function(pin) == GPIO_FUNC_PIO1 || gpio_get_function(pin) == GPIO_FUNC_PIO0 || oe(pin))
            reboot();
    if (shot.test.pattern == '0')
        for (unsigned pin : {4u, 5u, 6u})
            gpio_pull_up(pin);
    pio_clear_instruction_memory(pio1);
    const bool watch = board == shot.watch;
    if (watch)
        observe();
    else
        send_pairs();
    if (board == A)
        clocks();
    if (load_next) {
        // A low-priority 32-bit SRAM copy every 16 system cycles. Keep it
        // running through the entire trigger wait, flight and capture.
        auto d = dma_channel_get_default_config(7);
        channel_config_set_read_increment(&d, false);
        channel_config_set_dreq(&d, dma_get_timer_dreq(0));
        dma_timer_set_fraction(0, 1, 16);
        dma_channel_configure(7, &d, &sink, &traffic, 0x0fffffffu, true);
    }
    if (data_oe() || clock_oe() != (board == A ? 3u : 0u))
        reboot();
    pio0->fdebug = 0xffffffff;
    pio1->fdebug = 0xffffffff;
    since = time_us_32();
    armed = true;
    pio_sm_set_enabled(pio0, watch ? 0 : 3, true);
    if (!watch)
        pio_set_sm_mask_enabled(pio1, 7, true);
    if (board == A) {
        busy_wait_us_32(10);
        pio_sm_set_enabled(pio0, 2, true);
    }
}
void step() {
    // On senders DMA 1 triggers DMA 0. Reading 0 first could catch it
    // before startup, then see 1 already done. Require the final address.
    if (left(1) || left(0) || dma_channel_is_busy(0) ||
        dma_channel_hw_addr(0)->write_addr != uintptr_t(trace71 + Bytes))
        return;
    busy_wait_us_32(50);
    __dmb();
    const bool watch = board == shot.watch;
    snap.count = Bytes;
    snap.status = (dma_channel_hw_addr(0)->ctrl_trig | dma_channel_hw_addr(1)->ctrl_trig) &
                  (DMA_CH0_CTRL_TRIG_READ_ERROR_BITS | DMA_CH0_CTRL_TRIG_WRITE_ERROR_BITS);
    snap.stall = pio0->fdebug & 0x101u; // SM0 RXSTALL or RXUNDER
    snap.oe = data_oe();
    snap.clock = clock_oe();
    snap.remaining = left(0);
    snap.position = dma_channel_hw_addr(0)->write_addr - uintptr_t(trace71);
    snap.finish = watch ? !(pio0->ctrl & 1u) : !left(8);
    snap.parked = watch ? 0 : pio_sm_get_pc(pio1, 0) == park;
    snap.tx = watch ? 0 : left(5);
    snap.traffic = load_next ? 0x0fffffffu - left(7) : 0;
    load_next = false;
    snap.hash = checksum(trace71, Bytes);
    done = true;
}
void command(const char *s) {
    char out[400];
    if (!strcmp(s, "info") && !armed)
        snprintf(out, sizeof out, "R71 idle %c %s hz=%u", 'A' + board, r71_uid,
                 unsigned(clock_get_hz(clk_sys)));
    else if (!strcmp(s, "load") && !armed) {
        load_next = true;
        return reply("LOAD");
    } else if (!strcmp(s, "stats") && done)
        snprintf(out, sizeof out,
                 "R71 %c %s size=%u dma=%u stall=%u oe=%u clock=%u left=%u finish=%u hash=%u pos=%u "
                 "parked=%u tx=%u audio=%u hz=%u copies=%u",
                 'A' + board, active, snap.count, snap.status, snap.stall, snap.oe, snap.clock,
                 snap.remaining, snap.finish, snap.hash, snap.position, snap.parked, snap.tx, audio(),
                 unsigned(clock_get_hz(clk_sys)), snap.traffic);
    else if (!armed && strlen(s) < sizeof active && shot.parse(s)) {
        strcpy(active, s);
        reply("ARM");
        uart_tx_wait_blocking(uart0);
        arm();
        return;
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
    if (board >= 3 || memcmp(ids[board], r71_uid, 17)) {
        watchdog_reboot(0, 0, 0);
        while (true)
            tight_loop_contents();
    }
    uart_init(uart0, 115200);
    gpio_pull_up(yd::uart_rx);
    gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
    gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
    for (unsigned i = 0; i < 9; ++i)
        dma_channel_claim(i);
    dma_timer_claim(0);
    quiet();
    scope_entry = pio_add_program(pio0, &scope_program);
    trigger = pio_add_program(pio0, &trigger_program);
    clock_entry = pio_add_program(pio0, &leader_program);
    high_entry = pio_add_program(pio0, &high_program);
    char id[70], line[24];
    snprintf(id, sizeof id, "YD role=%c id=%u uid=%s", role.name, code, r71_uid);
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
            load_next = false;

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
