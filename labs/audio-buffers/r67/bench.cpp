// R67 one SRAM program for the three probed YDs. Based on R38 3a5842d90eb6,
// Stack Boot's SRAM launcher and Probe Hub's dedicated-wire transport.
#include "hardware/clocks.h"
#include "hardware/sync.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "permit.hpp"
#include "transport.pio.h"
#include "guard.pio.h"
#include "yd_bench.hpp"
#include <cstdio>

using namespace trial;

extern "C" {
char __uninitialized_ram(r67_uid)[17];
alignas(4) uint8_t sample67[Capture];
Packet receipt67[7];
uint32_t listen67[3][N * 8];
}
namespace {
constexpr const char *ids[]{"5044187888936B1C", "50447350C057631C", "5044187858B16B0C"};

constexpr uint Outputs = (7u << 4) | (3u << 8);
Take mode;
unsigned board;
Schedule tx;
Flight flight;
Grant grant;
Packet send[Train], receive[3][Train];
uint mirror, listener, late_listener, distant, trigger, park;
uint length, since, elapsed, generation, armed_at, refill_at;
bool armed, done, training, prepared, resumed;
unsigned consumed;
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
    for (unsigned i = 0; i < 9; ++i)
        dma_channel_abort(i);
    for (unsigned i = 0; i < 4; ++i) {
        pio_sm_clear_fifos(pio0, i);
        pio_sm_clear_fifos(pio1, i);
    }
    armed = training = false;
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
void reset_pins() {
    quiet();
    if (audio())
        reboot();
    pio_clear_instruction_memory(pio1);
    for (unsigned pin : {4u, 5u, 6u, 8u, 9u})
        pio_gpio_init(pio1, pin);
    for (unsigned pin : {2u, 3u})
        if (gpio_get_function(pin) == GPIO_FUNC_PIO1 || oe(pin))
            reboot();
    view = {};
    view.ctrl = io_bank0_hw->io[4 + board].ctrl;
    view.pad = pads_bank0_hw->io[4 + board];
    if (view.ctrl != GPIO_FUNC_PIO1 || (view.pad & PADS_BANK0_GPIO0_OD_BITS))
        reboot();
}
void listeners(bool control) {
    for (uint i = 0; i < 3; ++i) {
        bool late = control && board == B && mode == Join;
        bool remote = !control && mode != Base && board == A && i == C;
        auto cfg = remote ? returned_program_get_default_config(distant)
                   : late ? late_listen_program_get_default_config(late_listener)
                          : listen_program_get_default_config(listener);
        sm_config_set_in_pins(&cfg, 4 + i);
        sm_config_set_in_shift(&cfg, false, true, 32);
        sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
        pio_sm_init(pio0, i, remote ? distant : late ? late_listener : listener, &cfg);
        auto rx = dma_channel_get_default_config(2 + i);
        channel_config_set_read_increment(&rx, false);
        channel_config_set_write_increment(&rx, true);
        channel_config_set_dreq(&rx, pio_get_dreq(pio0, i, false));
        dma_channel_configure(2 + i, &rx,
                              control ? static_cast<void *>(receive[i]) : static_cast<void *>(listen67[i]),
                              &pio0->rxf[i], control ? 8 * Train : 8 * N, true);
    }
}
void leader_clock(bool fixed, const uint32_t *p, unsigned words, bool high = false) {
    unsigned addr = pio_add_program(pio1, high ? &high_program : &leader_program);
    auto cfg = high ? high_program_get_default_config(addr) : leader_program_get_default_config(addr);
    sm_config_set_sideset_pins(&cfg, 8);
    sm_config_set_out_pins(&cfg, fixed ? 4 : 7, 1); // GP7 remains unmuxed
    sm_config_set_clkdiv(&cfg, clock_get_hz(clk_sys) / (Rate * 512.f));
    sm_config_set_out_shift(&cfg, false, !high, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
    pio_sm_set_pins_with_mask(pio1, 3, 0, Outputs);
    pio_sm_set_consecutive_pindirs(pio1, 3, 8, 2, true);
    if (fixed)
        pio_sm_set_consecutive_pindirs(pio1, 3, 4, 1, true);
    pio_sm_init(pio1, 3, addr, &cfg);
    if (high) {
        feed(pio1, 3, 127);
        pio_sm_exec(pio1, 3, pio_encode_mov(pio_y, pio_osr));
    } else {
        pio_sm_put(pio1, 3, 254);
        pio_sm_exec(pio1, 3, pio_encode_out(pio_y, 32));
        output(6, 3, p, words);
    }
}
void transmitter(pio_sm_config cfg, unsigned entry, const uint32_t *p, unsigned words) {
    sm_config_set_out_pins(&cfg, 4 + board, 1);
    sm_config_set_set_pins(&cfg, 4 + board, 1);
    sm_config_set_sideset_pins(&cfg, 4 + board);
    sm_config_set_in_pins(&cfg, 4);
    sm_config_set_in_shift(&cfg, false, false, 32);
    sm_config_set_out_shift(&cfg, false, true, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
    pio_sm_init(pio1, 0, entry, &cfg);
    output(5, 0, p, words);
}
void dedicated(const uint32_t *p, unsigned words) {
    if (board == A)
        leader_clock(true, p, words);
    else {
        auto f = pio_add_program(pio1, &follower_program);
        transmitter(follower_program_get_default_config(f), f, p, words);
    }
}
void start(bool fixed) {
    pio0->fdebug = 0xffffffff;
    pio1->fdebug = 0xffffffff;
    since = time_us_32();
    armed = true;
    pio_set_sm_mask_enabled(pio0, training ? 7 : 15, true);
    uint mask = training ? 0 : 6;
    if (!fixed || board != A)
        mask |= 1;
    pio_set_sm_mask_enabled(pio1, mask, true);
    if (board == A) {
        busy_wait_us_32(10);
        pio_sm_set_enabled(pio1, 3, true);
    }
}
void train(Take t) {
    reset_pins();
    prepared = done = resumed = false;
    mode = t;
    grant = {};
    training = true;
    consumed = 0;
    memset(receipt67, 0, sizeof receipt67);
    memset(send, 0, sizeof send);
    if (board == A) {
        if (++generation > 255)
            reboot();
        for (unsigned k = 0; k < Train; ++k)
            send[k] = packet(generation, k, Beacon, A);
    }
    listeners(true);
    dedicated(reinterpret_cast<uint32_t *>(send), Train * 8);
    start(true);
}
// RX DMA is the clock for this state machine. ACK and FINAL are staged
// well ahead of the TX FIFO. An obsolete vote cannot replace a missing one.
void process() {
    unsigned got = Train * 8 - std::max({left(2), left(3), left(4)});
    if (got < (consumed + 1) * 8)
        return;
    __dmb();
    const auto &p = receive[A][consumed];
    unsigned n = p.sync & 65535, sess = (p.sync >> 16) & 255;
    unsigned k = n - Start;
    if (!consumed) {
        if (!sess || sess != (board == A ? generation : generation + 1) || k > Vote - 8)
            grant.lost = 1;
        if (board != A)
            generation = sess;
        grant.session = sess;
        grant.first = n;
        receipt67[0] = p;
    } else if (n != grant.last + 1)
        grant.lost = 1;
    if (consumed == 1) {
        grant.second = n;
        receipt67[1] = p;
    }
    if (!p.valid(grant.session, n, Beacon, A) && !(k == Vote && p.valid(grant.session, n, Ack, A)) &&
        !(k == Final && p.valid(grant.session, n, Commit, A)))
        grant.lost = 1;
    if (mode == Post && board == B && k == Vote + 1)
        grant.lost = 1; // local receive loss
    grant.last = n;
    if (consumed == 1 && !grant.lost && !(mode == NoA + board)) {
        const unsigned when = mode == DelayAck && board == B ? Decide + 8 : Vote;
        if (left(board == A ? 6 : 5) > (Train - when) * 8) {
            Packet a = packet(sess, when, Ack, board);
            if (board == B && mode == Wrong)
                a.start++;
            if (board == B && mode == Old)
                a.epoch--;
            a.seal();
            send[when] = a;
            __dmb();
            grant.sent = when;
        }
    }
    if (k == Vote)
        for (unsigned i = 0; i < 3; ++i) {
            receipt67[2 + i] = receive[i][consumed];
            grant.vote(receipt67[2 + i], i);
        }
    if (k == Decide && board == A && grant.approve() && mode != Lost && left(6) > (Train - Final) * 8) {
        send[Final] = packet(sess, Final, Commit, A);
        __dmb();
    }
    if (k == Decide + 8)
        receipt67[5] = receive[B][consumed];
    if (k == Final) {
        receipt67[6] = p;
        if (mode != LoseA + board)
            grant.accept(p);
    }
    ++consumed;
    if (n == First - 1 || consumed == Train) {
        busy_wait_us_32(8);
        quiet();
        prepared = grant.first && grant.last == First - 1;
        armed_at = time_us_32();
    }
}
void capture(bool protect) {
    auto sample = dma_channel_get_default_config(0);
    channel_config_set_transfer_data_size(&sample, DMA_SIZE_8);
    channel_config_set_high_priority(&sample, true);
    channel_config_set_read_increment(&sample, false);
    channel_config_set_write_increment(&sample, true);
    const volatile void *src = &pio1->dbg_padoe;
    if (mode == Pad)
        src = reinterpret_cast<const volatile uint8_t *>(&io_bank0_hw->io[4 + board].status) + 1;
    dma_channel_configure(0, &sample, sample67, src, length, false);
    auto conf = dma_channel_get_default_config(1);
    channel_config_set_dreq(&conf, pio_get_dreq(pio0, 3, false));
    channel_config_set_read_increment(&conf, false);
    auto cfg = trigger_program_get_default_config(trigger);
    sm_config_set_jmp_pin(&cfg, 8);
    pio_sm_init(pio0, 3, trigger, &cfg);
    feed(pio0, 3, pio_encode_jmp(park));
    if (protect) {
        channel_config_set_chain_to(&conf, 8);
        dma_channel_configure(8, &conf, &pio1->sm[0].instr, &pio0->rxf[3], 1, false);
    }
    dma_channel_configure(1, &conf, &dma_hw->multi_channel_trigger, &pio0->rxf[3], 1, true);
    for (uint sm = 1; sm <= 2; ++sm) {
        cfg = mirror_program_get_default_config(mirror);
        sm_config_set_in_pins(&cfg, 7 + sm);
        sm_config_set_set_pins(&cfg, 1 + sm, 1);
        pio_sm_init(pio1, sm, mirror, &cfg);
    }
    listeners(false);
}
void arm(Take t) {
    reset_pins();
    mode = t;
    done = prepared = resumed = false;
    refill_at = 0;
    const bool old = mode <= Missed;
    const bool stop = mode == High || mode == Low || mode == Reset;
    length = old ? Capture : stop ? 15000 : Samples;
    if (!tx.prepare(board))
        reboot();
    memset(listen67, 0, sizeof listen67);
    mirror = pio_add_program(pio1, &mirror_program);
    park = 0;
    if (mode == Base)
        dedicated(tx.data, N * 8);
    else {
        if (!old)
            flight.prepare(board, mode, grant);
        if (board == A || mode == Missed) {
            unsigned off = pio_add_program(pio1, &guarded_program);
            park = off + guarded_offset_park;
            bool skip = mode == Missed && board == B;
            transmitter(guarded_program_get_default_config(off), off + (skip ? 0 : guarded_offset_normal),
                        old ? tx.pulses : flight.pulses, old ? 16 * N : 16 * Len);
        } else {
            unsigned off = pio_add_program(pio1, &numbered_program);
            park = off + numbered_offset_park;
            bool skip = board == B && (mode == Periodic || mode == Interval || mode == PerFrame);
            bool cut = board == B && (mode == Starve || mode == LateDMA);
            transmitter(numbered_program_get_default_config(off), off + (skip ? 0 : numbered_offset_normal),
                        flight.pulses, cut ? Short : 15 * Len);
            if (mode == LateDMA && board == B)
                output(7, 0, flight.pulses + Short, 15 * Len - Short, false);
        }
        if (board == A)
            leader_clock(false, tx.data, old ? 8 * N : (stop || mode == Resume) ? 4 : Len * 8, mode == High);
    }
    capture(!old);
    start(mode == Base);
}
void step() {
    elapsed = time_us_32() - since;
    if (elapsed > 3500000) {
        quiet();
        return;
    }
    if (training) {
        process();
        return;
    }
    if (mode == LateDMA && board == B && !refill_at && left(2) <= 8 * N - 20) {
        refill_at = 8 * N - left(2);
        dma_start_channel_mask(1u << 7);
    }
    if (mode == Resume && board == A && !resumed && elapsed >= 40) {
        resumed = true;
        output(6, 3, tx.data + 4, Len * 8 - 4);
    }
    if (left(1) || left(0))
        return;
    busy_wait_us_32(150);
    __dmb();
    view.active = oe(4 + board);
    view.status = io_bank0_hw->io[4 + board].status;
    view.pio = pio1->dbg_padoe;
    view.stalled = pio1->fdebug;
    for (unsigned i = 0; i < 3; ++i)
        view.n[i] = N * 8 - left(2 + i);
    view.txleft = board == A && mode == Base ? left(6) : left(5);
    view.refill = mode == LateDMA && board == B ? left(7) : 0;
    view.parked = mode != Base && pio_sm_get_pc(pio1, 0) == park;
    view.local = audio();
    view.clock = (gpio_get_all() >> 4) & 0x3f;
    done = true;
}
void command(const char *s) {
    char out[480];
    if (!strcmp(s, "info"))
        snprintf(out, sizeof out, "R67 idle %c %s hz=%u", 'A' + board, r67_uid,
                 unsigned(clock_get_hz(clk_sys)));
    else if (!strcmp(s, "proof")) {
        snprintf(out, sizeof out,
                 "ACK %c %s ready=%u session=%u first=%u second=%u mask=%u sent=%u commit=%u lost=%u last=%u "
                 "count=%u oe=%u",
                 'A' + board, labels[mode], prepared, grant.session, grant.first, grant.second, grant.mask,
                 grant.sent, grant.committed, grant.lost, grant.last, consumed, oe(4 + board));
    } else if (!strcmp(s, "stats") && done) {
        snprintf(out, sizeof out,
                 "R67 %c %s size=%u accepted=%u stale=%u ctrl=%u pad=%u oe=%u status=%u pio=%u stall=%u "
                 "rx0=%u rx1=%u rx2=%u tx=%u refill=%u audio=%u lines=%u parked=%u timer=%u at=%u",
                 'A' + board, labels[mode], length, tx.accepted, tx.stale, view.ctrl, view.pad, view.active,
                 view.status, view.pio, view.stalled, view.n[0], view.n[1], view.n[2], view.txleft,
                 view.refill, view.local, view.clock, view.parked, mode > Missed && !left(8), refill_at);
    } else if (!armed) {
        for (unsigned i = 0; i < Count; ++i) {
            if (!strncmp(s, "sync-", 5) && !strcmp(s + 5, labels[i])) {
                reply("TRAIN");
                uart_tx_wait_blocking(uart0);
                train(Take(i));
                return;
            }
            if (!strncmp(s, "R67-", 4) && !strcmp(s + 4, labels[i]) &&
                (i <= Missed || (prepared && i == mode && time_us_32() - armed_at < 3500000))) {
                reply("ARM");
                uart_tx_wait_blocking(uart0);
                arm(Take(i));
                return;
            }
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
    if (board >= 3 || memcmp(ids[board], r67_uid, 17)) {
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
    quiet();
    listener = pio_add_program(pio0, &listen_program);
    late_listener = pio_add_program(pio0, &late_listen_program);
    distant = pio_add_program(pio0, &returned_program);
    trigger = pio_add_program(pio0, &trigger_program);
    char id[70], line[24];
    snprintf(id, sizeof id, "YD role=%c id=%u uid=%s", role.name, code, r67_uid);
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
            prepared = false;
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
