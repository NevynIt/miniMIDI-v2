// One SRAM image, verified UID and strap. R67 pulse gate, R72 follower
// phase and clock-loss trip. No flash writes, I2C, audio or USB.
#include "hardware/clocks.h"
#include "hardware/sync.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/structs/padsbank0.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "guard.pio.h"
#include "turn.pio.h"
#include "yd_bench.hpp"
#include "plan.hpp"
#ifdef GROUPED_PCM
#include "../r81/grouped.hpp"
#define SESSION "R81"
#else
#define SESSION "R39"
#endif
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace d0;
struct Record {
    uint8_t oe[Samples];
    uint32_t samples[RX];
};
extern "C" {
char __uninitialized_ram(uid39)[17];
alignas(4) Record records39[4];
}
namespace {
constexpr const char *ids[]{"5044187888936B1C", "50447350C057631C", "5044187858B16B0C"};
constexpr uint32_t pins = 0x370; // GP4,5,6,8,9
constexpr unsigned Tx = 0;
unsigned board, mirror, addr, park, clockEntry, trigger, listener, since, stage;
unsigned zero;
Lease grant;
Setup s;
Queue q;
bool armed, done, failed;
unsigned testPull;
Record *record;
struct Result {
    unsigned err, remaining, tx, pc, status, dir, ctrl, pad, wire, rxerr;
    uint32_t hash;
} snap;

void reply(const char *text) {
    uart_puts(uart0, text);
    uart_putc_raw(uart0, '\n');
}
unsigned left(unsigned ch) { return dma_channel_hw_addr(ch)->transfer_count; }
unsigned enables() {
    unsigned n = 0;
    for (unsigned pin : {2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 18u, 19u, 20u})
        if (io_bank0_hw->io[pin].status & (1u << 13))
            n |= 1u << pin;
    return n;
}
bool clear() { return !enables() && !(pio0->dbg_padoe & pins) && !(pio1->dbg_padoe & pins); }
[[noreturn]] void stop() {
    // Emergency path inhibits the pads without depending on the PIO or mux.
    for (unsigned pin : {4u, 5u, 6u, 8u, 9u})
        hw_set_bits(&pads_bank0_hw->io[pin], 128u);
    watchdog_reboot(0, 0, 10);
    while (true)
        tight_loop_contents();
}
void release() {
    // The normal path never hides a driven pin by changing its function.
    // Stop the SMs first, then clear the direction latches while still muxed.
    pio_set_sm_mask_enabled(pio1, 15, false);
    pio_set_sm_mask_enabled(pio0, 15, false);
    for (unsigned ch = 0; ch < 6; ++ch)
        dma_channel_abort(ch);
    pio_sm_set_pindirs_with_mask(pio1, 0, 0, pins | 12u);
    pio_sm_set_pindirs_with_mask(pio0, 2, 0, pins);
    for (unsigned i = 0; i < 4; i++) {
        pio_sm_clear_fifos(pio0, i);
        pio_sm_clear_fifos(pio1, i);
    }
    busy_wait_us_32(2);
    if (!clear())
        stop();
    for (unsigned pin : {4u, 5u, 6u}) {
        gpio_disable_pulls(pin);
        if (gpio_get_function(pin) != GPIO_FUNC_SIO)
            gpio_init(pin);
    }
    for (unsigned pin : {8u, 9u}) {
        if (gpio_get_function(pin) != GPIO_FUNC_SIO)
            gpio_init(pin);
        gpio_pull_down(pin);
    }
    if (!clear())
        stop();
    armed = done = false;
    testPull = 0;
}
void feed(PIO p, unsigned sm, uint32_t x) {
    pio_sm_put(p, sm, x);
    pio_sm_exec(p, sm, pio_encode_pull(false, true));
}
void clocks() {
    auto cfg = base39_program_get_default_config(clockEntry);
    sm_config_set_sideset_pins(&cfg, 8);
    sm_config_set_clkdiv_int_frac(&cfg, 4, 226);
    sm_config_set_out_shift(&cfg, false, true, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
    pio_sm_set_pins_with_mask(pio0, 2, 0, 3u << 8);
    pio_sm_init(pio0, 2, clockEntry, &cfg);
    pio_sm_put(pio0, 2, 254);
    pio_sm_exec(pio0, 2, pio_encode_out(pio_y, 32));
    if (!clear())
        stop();
    for (unsigned pin : {8u, 9u})
        pio_gpio_init(pio0, pin);
    pio_sm_set_consecutive_pindirs(pio0, 2, 8, 2, true);
    auto cfgDMA = dma_channel_get_default_config(5);
    channel_config_set_dreq(&cfgDMA, pio_get_dreq(pio0, 2, true));
    channel_config_set_read_increment(&cfgDMA, false);
    dma_channel_configure(5, &cfgDMA, &pio0->txf[2], &zero, s.bits() / 32, true);
}
void receiver() {
    auto cfg = read39_program_get_default_config(listener);
    sm_config_set_in_pins(&cfg, 4);
    sm_config_set_in_shift(&cfg, false, true, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
    pio_sm_init(pio0, 0, listener, &cfg);
    auto d = dma_channel_get_default_config(3);
    channel_config_set_read_increment(&d, false);
    channel_config_set_write_increment(&d, true);
    channel_config_set_dreq(&d, pio_get_dreq(pio0, 0, false));
    dma_channel_configure(3, &d, record->samples, &pio0->rxf[0], s.bits() / 8, true);
}
void transmitter() {
    unsigned pin = 4 + s.lane();
    auto cfg =
        board == A ? guarded_program_get_default_config(addr) : numbered_program_get_default_config(addr);
    sm_config_set_out_pins(&cfg, pin, 1);
    sm_config_set_sideset_pins(&cfg, pin);
    sm_config_set_in_pins(&cfg, s.phase == Isolated ? 9 : 4);
    sm_config_set_in_shift(&cfg, false, false, 32);
    sm_config_set_out_shift(&cfg, false, true, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
    unsigned offset = board == A ? guarded_offset_normal : numbered_offset_normal;
    if (s.test == Late && s.phase == Play)
        offset = 0;
    pio_sm_init(pio1, Tx, addr + offset, &cfg);
#ifdef GROUPED_PCM
    grouped::make(q, s, grant);
#else
    q.make(s, grant);
#endif
    auto d = dma_channel_get_default_config(4);
    channel_config_set_dreq(&d, pio_get_dreq(pio1, Tx, true));
    dma_channel_configure(4, &d, &pio1->txf[Tx], q.tx, q.used, true);
    if (!clear())
        stop();
    pio_gpio_init(pio1, pin);
    if (io_bank0_hw->io[pin].ctrl != GPIO_FUNC_PIO1 || pads_bank0_hw->io[pin] != 0x42 || !clear())
        stop();
    for (unsigned sm = 1; sm <= 2; sm++) {
        cfg = mirror_program_get_default_config(mirror);
        sm_config_set_in_pins(&cfg, 7 + sm);
        sm_config_set_set_pins(&cfg, 1 + sm, 1);
        pio_sm_init(pio1, sm, mirror, &cfg);
    }
}
void recorder() {
    auto d = dma_channel_get_default_config(0);
    channel_config_set_transfer_data_size(&d, DMA_SIZE_8);
    channel_config_set_high_priority(&d, true);
    channel_config_set_read_increment(&d, false);
    channel_config_set_write_increment(&d, true);
    const volatile void *src = &pio1->dbg_padoe;
    if (s.pad)
        src = reinterpret_cast<const volatile uint8_t *>(&io_bank0_hw->io[4].status) + 1;
    dma_channel_configure(0, &d, record->oe, src, s.size(), false);
    auto c = trigger_program_get_default_config(trigger);
    sm_config_set_jmp_pin(&c, 8);
    pio_sm_init(pio0, 3, trigger, &c);
    feed(pio0, 3, pio_encode_jmp(park) | pio_encode_sideset_opt(1, 0));
    // Channel 2 terminates the chain. Inheriting channel 1 here would re-arm the trigger.
    auto t = dma_channel_get_default_config(2);
    channel_config_set_dreq(&t, pio_get_dreq(pio0, 3, false));
    channel_config_set_read_increment(&t, false);
    dma_channel_configure(2, &t, &pio1->sm[0].instr, &pio0->rxf[3], 1, false);
    channel_config_set_chain_to(&t, 2);
    dma_channel_configure(1, &t, &dma_hw->multi_channel_trigger, &pio0->rxf[3], 1, true);
}
void arm() {
    if (!clear() || failed || armed || testPull)
        stop();
    snap = {};
    record = records39 + (s.phase == Isolated ? 0 : s.phase);
    memset(record, 0, sizeof *record);
    recorder();
    receiver();
    transmitter();
    if (board == A)
        clocks();
    if (enables() != (board == A ? 0x300u : 0u))
        stop();
    pio0->fdebug = 0xffffffff;
    pio1->fdebug = 0xffffffff;
    armed = true;
    since = time_us_32();
    pio_set_sm_mask_enabled(pio0, 9, true);
    pio_set_sm_mask_enabled(pio1, 7, true);
    if (board == A) {
        busy_wait_us_32(10);
        pio_sm_set_enabled(pio0, 2, true);
    }
}
void decode() {
    auto got = [](unsigned i, unsigned w, unsigned who) {
        return word(record->samples, s.separate ? who : 0, i, w);
    };
    if (s.phase == Isolated) {
        for (unsigned i = 0; i < 3; i++)
            if (got(i, 2 + i * 2, s.writer) != grant.value(s, i, 2 + i * 2, s.writer))
                snap.rxerr |= 1u << i;
        return;
    }
    bool aligned = true;
    for (unsigned i = 0; i < s.bits() / 256; i++)
        if (got(i, 0, A) != s.number(i))
            aligned = false;
    if (!aligned)
        snap.rxerr |= 0x8000;
    if (s.phase == Proposal) {
        unsigned map = got(0, 4, A);
#ifdef GROUPED_PCM
        grant.proposed = aligned && grouped::valid(map) && (board != A || grant.plan == map);
#else
        grant.proposed = aligned && (map == WidePlan || map == Rotate) && (board != A || grant.plan == map);
#endif
        if (grant.proposed)
            grant.plan = map;
        s.test = map == WidePlan ? Wide : s.test;
    } else if (s.phase == Votes) {
        if (aligned && grant.proposed)
            for (unsigned i = 0; i < 3; i++)
                if (got(i, 4, i) == grant.approval(i))
                    grant.mask |= 1u << i;
    } else if (s.phase == Decision) {
        grant.committed = aligned && grant.proposed && grant.mask == 7 && got(0, 4, A) == grant.commit();
    } else {
#ifdef GROUPED_PCM
        snap.rxerr |= grouped::check(s, grant, record->samples);
#else
        for (unsigned i = 0; i < s.bits() / 256; i++)
            for (unsigned w : {2u, 4u, 6u}) {
                unsigned who = grant.owner(s, i, w);
                if (who < 3 && got(i, w, who) != grant.value(s, i, w, who))
                    snap.rxerr |= 1u << who;
            }
#endif
        grant.spent = true;
    }
}
void step() {
    if (!armed || done)
        return;
    if (time_us_32() - since > 1500000) {
        failed = true;
        release();
        return;
    }
    if (left(1) || left(0) || dma_channel_is_busy(0) ||
        dma_channel_hw_addr(0)->write_addr != uintptr_t(record->oe + s.size()))
        return;
    busy_wait_us_32(35);
    __dmb();
    const unsigned pin = 4 + s.lane();
    snap.status = io_bank0_hw->io[pin].status;
    snap.dir = pio1->dbg_padoe;
    snap.ctrl = io_bank0_hw->io[pin].ctrl;
    snap.pad = pads_bank0_hw->io[pin];
    snap.pc = pio_sm_get_pc(pio1, Tx);
    snap.remaining = left(3);
    snap.tx = left(4);
    if (snap.status & 0x3000u || snap.dir & 0x70u || snap.pad != 0x42 || snap.ctrl != GPIO_FUNC_PIO1 ||
        snap.pc != park || left(2) || snap.remaining || (pio0->fdebug & 0x101u))
        snap.err |= 1;
    for (unsigned ch = 0; ch < 6; ch++)
        if (dma_channel_hw_addr(ch)->ctrl_trig & 0xc0000000u)
            snap.err |= 2;
    if (enables() != (board == A ? 0x300u : 0u))
        snap.err |= 4;
    if (snap.err) {
        failed = true;
        release();
        return;
    }
    // Preserve the parked GP4 function for the peer pull test. Remove clock
    // enables now. No reconfiguration of any output until the checks pass.
    pio_set_sm_mask_enabled(pio0, 15, false);
    pio_sm_set_pindirs_with_mask(pio0, 2, 0, 3u << 8);
    if (!clear())
        stop();
    decode();
    snap.hash = checksum(record->oe, s.size());
    snap.wire = checksum(reinterpret_cast<uint8_t *>(record->samples), s.bits() / 2);
    done = true;
}
void status() {
    uint32_t start = gpio_get(4), bad = 0;
    for (unsigned k = 0; k < 64; ++k) {
        busy_wait_us_32(2);
        bad += gpio_get(4) != start;
    }
    char msg[196];
    snprintf(msg, sizeof msg, "PAD %c oe=%x dir=%x ctrl=%x pad=%x status=%x level=%u changed=%u", 'A' + board,
             enables(), unsigned(pio1->dbg_padoe), unsigned(io_bank0_hw->io[4].ctrl),
             unsigned(pads_bank0_hw->io[4]), unsigned(io_bank0_hw->io[4].status), start, bad);
    reply(msg);
}
unsigned assessed = 0, pulls = 0;
bool parse(const char *line) {
    if (armed || failed)
        return false;
    if (strlen(line) == 4 && line[0] == 'I' && line[1] >= 'A' && line[1] <= 'C' &&
        (line[2] == 'D' || line[2] == 'P') && (line[3] == '0' || line[3] == '1')) {
        s = {};
        s.board = board;
        s.phase = Isolated;
        s.writer = line[1] - 'A';
        s.level = line[3] - '0';
        s.pad = line[2] == 'P';
        pulls = 0;
        stage = 0;
        return true;
    }
    if (strlen(line) == 6 && (line[0] == 'S' || line[0] == 'G')) {
        bool separate = line[0] == 'S';
        const char *names = "PWVNLXTC";
        auto type = strchr(names, line[1]);
        if (!type || (!separate && (type - names > 3 || assessed != 0xfff)))
            return false;
        unsigned n = 0;
        for (unsigned k = 2; k < 6; k++) {
            if (line[k] < '0' || line[k] > '9')
                return false;
            n = n * 10 + line[k] - '0';
        }
        auto t = Test(type - names);
        if (t == Wide && board != A)
            return false;
        if ((t == Vanish || t == NoVote || t == Late || t == Starved) && board != B)
            return false;
        if (t == Damaged && board != A)
            return false;
#ifdef GROUPED_PCM
        if (t == Wide || t == Starved || t == Cut || !grouped::offer(n) ||
            !grant.open(n, board == A ? grouped::offer(n) : 0))
#else
        if (!grant.open(n, board == A ? (t == Wide ? WidePlan : Rotate) : 0))
#endif
            return false;
        s = {};
        s.id = n;
        s.board = board;
        s.phase = Proposal;
        s.test = t;
        s.separate = separate;
        stage = 1;
        return true;
    }
    if (stage && stage <= 3 && line[0] == " VCD"[stage] && line[1] == 0 && !grant.spent) {
        s.phase = Phase(stage++);
        return true;
    }
    return false;
}
void command(const char *line) {
    char msg[300];
    if (!strcmp(line, "info")) {
        snprintf(msg, sizeof msg, SESSION " %c %s hz=%u ready=%x failed=%u", 'A' + board, uid39,
                 unsigned(clock_get_hz(clk_sys)), assessed, failed);
    } else if (!strcmp(line, "stats") && armed && !done) {
        snprintf(msg, sizeof msg, "BUSY %c counts=%u/%u/%u/%u/%u/%u pc=%u/%u/%u dir=%x", 'A' + board, left(0),
                 left(1), left(2), left(3), left(4), left(5), pio_sm_get_pc(pio1, 0), pio_sm_get_pc(pio0, 2),
                 pio_sm_get_pc(pio0, 3), unsigned(pio1->dbg_padoe));
    } else if (!strcmp(line, "stats") && (done || failed)) {
        snprintf(msg, sizeof msg,
                 SESSION " %c err=%x id=%x map=%x yes=%x ok=%x used=%x got=%x dir=%x ctrl=%x pad=%x status=%x "
                 "pc=%x park=%x rem=%x tx=%x size=%x hash=%x wire=%x",
                 'A' + board, snap.err | (failed ? 8 : 0), s.id, grant.plan, grant.mask, grant.committed,
                 grant.spent, snap.rxerr, snap.dir, snap.ctrl, snap.pad, snap.status, snap.pc, park,
                 snap.remaining, snap.tx, s.size(), snap.hash, snap.wire);
    } else if (!strcmp(line, "pin"))
        return status();
    else if (strlen(line) == 2 && line[0] == 'U' && strchr("01-", line[1]) && done && s.phase == Isolated &&
             board != s.writer && clear()) {
        unsigned p = line[1] == '-' ? 0 : line[1] == '1' ? 2 : 1;
        if (testPull && p)
            return reply("REJECT");
        gpio_set_pulls(4, p == 2, p == 1);
        testPull = p;
        pulls |= p;
        return reply("PULL");
    } else if (parse(line)) {
        reply("ARM");
        uart_tx_wait_blocking(uart0);
        arm();
        return;
    } else
        return reply("REJECT");
    reply(msg);
}
} // namespace
int main() {
    timer_hw->dbgpause = 0;
    watchdog_enable(2500, false);
    set_sys_clock_khz(120000, true);
    for (unsigned pin : {26u, 27u}) {
        gpio_init(pin);
        gpio_pull_up(pin);
    }
    busy_wait_ms(1);
    auto first = gpio_get_all();
    busy_wait_ms(1);
    auto code = yd::identify(first, gpio_get_all());
    board = yd::roles[code].tx_lane;
    if (board >= 3 || memcmp(ids[board], uid39, 17) || !clear())
        stop();
    for (unsigned pin : {4u, 5u, 6u}) {
        gpio_set_drive_strength(pin, GPIO_DRIVE_STRENGTH_2MA);
        gpio_set_slew_rate(pin, GPIO_SLEW_RATE_SLOW);
        gpio_set_input_hysteresis_enabled(pin, true);
    }
    for (unsigned ch = 0; ch < 6; ch++)
        dma_channel_claim(ch);
    release();
    mirror = pio_add_program(pio1, &mirror_program);
    addr = pio_add_program(pio1, board == A ? &guarded_program : &numbered_program);
    park = addr + (board == A ? guarded_offset_park : numbered_offset_park);
    if (board != A) { // R72 bit-32 phase fix
#ifdef GROUPED_PCM
        constexpr unsigned skip = grouped::First - 35;
#else
        constexpr unsigned skip = 5;
#endif
        pio1->instr_mem[addr + numbered_offset_data] = pio_encode_set(pio_y, skip) | pio_encode_delay(5);
    }
    clockEntry = pio_add_program(pio0, &base39_program);
    listener = pio_add_program(pio0, &read39_program);
    trigger = pio_add_program(pio0, &trigger_program);
    // Start DMA on the unframed clock prelude, before the first sync bit.
    pio0->instr_mem[trigger + 2] = pio_encode_wait_gpio(true, 8);
    uart_init(uart0, 115200);
    gpio_pull_up(1);
    gpio_set_function(0, GPIO_FUNC_UART);
    gpio_set_function(1, GPIO_FUNC_UART);
    char id[72], line[18];
    snprintf(id, sizeof id, "YD role=%c id=%u uid=%s", 'A' + board, code, uid39);
    unsigned n = 0;
    auto boot = time_us_64();
    while (time_us_64() - boot < 900000000ull) {
        watchdog_update();
        step();
        if (armed && done && time_us_32() - since > 5000000) {
            failed = true;
            release();
        }
        if (!uart_is_readable(uart0))
            continue;
        char c = uart_getc(uart0);
        if (c == '!') {
            if (done && s.phase == Isolated && !snap.rxerr && !testPull &&
                (board != (s.writer + 1) % 3 || pulls == 3))
                assessed |= 1u << (s.writer * 4 + 2 * s.pad + s.level);
            release();
            n = 0;
            reply("IDLE");
        } else if (c == '?') {
            n = 0;
            reply(id);
        } else if (c == '\n') {
            if (n && n < sizeof line) {
                line[n] = 0;
                command(line);
            }
            n = 0;
        } else if (n < sizeof line && c >= ' ' && c <= '~')
            line[n++] = c;
        else
            n = sizeof line;
    }
    release();
    watchdog_reboot(0, 0, 10);
    while (true)
        tight_loop_contents();
}
