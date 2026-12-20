// R37 one SRAM image for all three probed YDs. PIO startup, watchdog
// and SRAM handback adapted from Stack Boot R23 bc17b94139ff and R02.
// Four DMA channels. SM0 drives only the assigned wire. SM1..3 sample
// GP4..6 respectively, including the local transmitter via its input pad.
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "lane.hpp"
#include "transport.pio.h"
#include "yd_bench.hpp"
#include <cstdio>
using namespace lane37;
using mm::Rate;
using mm::Words;

extern "C" {
char __uninitialized_ram(r37_uid)[17];
Record capture[Slots];
Wire witness[std::size(windows)];
}
namespace {
constexpr const char *ids[] = {"5044187888936B1C", "50447350C057631C", "5044187858B16B0C"};
constexpr unsigned SlotWords = sizeof(Wire) / 4, LaneBytes = sizeof(Wire) * Ring;
static_assert(LaneBytes == 8192);
alignas(LaneBytes) Wire lane[4][Ring];
Wire logical, staging;
Node node;
uint dma[4], master, follower, listen;
unsigned board;
bool running;
uint32_t armedAt, lastData, firstData;
enum Stop { Idle, Complete, Aborted, NoClock, Timeout, Overrun };
struct {
    unsigned before, disabled, quiet, after, local, count, txLate, workUs, worstUs, pio, slow, workTotal,
        skew, backlog;
    Stop reason;
} stats{};
void reply(const char *text) {
    uart_puts(uart0, text);
    uart_puts(uart0, "\n");
}
void release() {
    for (uint i : {4u, 5u, 6u, 8u, 9u}) {
        gpio_init(i);
        gpio_pull_down(i);
    }
}
void stop(Stop reason) {
    if (!running)
        return;
    pio_set_sm_mask_enabled(pio1, 15, false);
    release();
    stats.pio = pio1->fdebug;
    for (uint i = 0; i < 4; i++) {
        dma_channel_abort(dma[i]);
        pio_sm_clear_fifos(pio1, i);
    }
    running = false;
    stats.reason = reason;
}
void arm() {
    stats = {};
    node.id = board;
    for (unsigned k = 0; k < Hop; k++)
        node.prepare(k, nullptr, lane[0][k]);
    for (uint i : {4u, 5u, 6u, 8u, 9u})
        pio_gpio_init(pio1, i);
    pio_sm_set_consecutive_pindirs(pio1, 0, 4, 6, false);
    for (unsigned sm = 1; sm <= 3; sm++) {
        auto cfg = listen_program_get_default_config(listen);
        sm_config_set_in_pins(&cfg, 3 + sm);
        sm_config_set_in_shift(&cfg, false, true, 32);
        sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
        pio_sm_init(pio1, sm, listen, &cfg);
        auto conf = dma_channel_get_default_config(dma[sm]);
        channel_config_set_read_increment(&conf, false);
        channel_config_set_write_increment(&conf, true);
        channel_config_set_ring(&conf, true, 13);
        channel_config_set_dreq(&conf, pio_get_dreq(pio1, sm, false));
        dma_channel_configure(dma[sm], &conf, lane[sm], &pio1->rxf[sm], UINT32_MAX, true);
    }
    auto cfg =
        board ? follower_program_get_default_config(follower) : leader_program_get_default_config(master);
    sm_config_set_out_pins(&cfg, 4 + board, 1);
    sm_config_set_set_pins(&cfg, 4 + board, 1);
    sm_config_set_out_shift(&cfg, false, true, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
    if (!board) {
        sm_config_set_clkdiv(&cfg, clock_get_hz(clk_sys) / (Rate * 512.f));
        sm_config_set_sideset_pins(&cfg, 8);
        pio_sm_set_pins_with_mask(pio1, 0, 0, (3u << 8) | (1u << 4));
        pio_sm_set_consecutive_pindirs(pio1, 0, 8, 2, true);
        pio_sm_set_consecutive_pindirs(pio1, 0, 4, 1, true);
    }
    pio_sm_init(pio1, 0, board ? follower : master, &cfg);
    if (!board) {
        pio_sm_put(pio1, 0, 254);
        pio_sm_exec(pio1, 0, pio_encode_out(pio_y, 32));
    }
    auto conf = dma_channel_get_default_config(dma[0]);
    channel_config_set_ring(&conf, false, 13);
    channel_config_set_dreq(&conf, pio_get_dreq(pio1, 0, true));
    dma_channel_configure(dma[0], &conf, &pio1->txf[0], lane[0], UINT32_MAX, true);
    pio1->fdebug = 0xffffffff;
    running = true;
    armedAt = lastData = time_us_32();
    pio_set_sm_mask_enabled(pio1, 14, true);
    busy_wait_us_32(5);
    pio_sm_set_enabled(pio1, 0, true);
}
inline uint32_t words(unsigned sm) { return ~dma_channel_hw_addr(dma[sm])->transfer_count; }
void step() {
    const unsigned now = time_us_32();
    if (now - armedAt > 9000000)
        return stop(Timeout);
    const unsigned a = words(1), b = words(2), c = words(3), k = stats.count;
    const unsigned low = std::min(a, std::min(b, c)), high = std::max(a, std::max(b, c));
    if (k == Slots) {
        if (low >= (Slots + 2) * SlotWords)
            return stop(Complete);
    } else if (low >= (k + 1) * SlotWords) {
        lastData = now;
        const unsigned queued = high - k * SlotWords;
        if (queued >= (Ring - 1) * SlotWords)
            return stop(Overrun);
        __dmb();
        // A whole invalid guard slot on either edge. Keep RX and serializer
        // synchronized but force the physical D2 output enable low.
        auto driven = [](unsigned pin) { return (io_bank0_hw->io[pin].status >> 13) & 1u; };
        stats.local |= driven(18) | driven(19) | driven(20);
        if (board == C) {
            if (k == Cut) {
                stats.before = driven(6);
                gpio_set_oeover(6, GPIO_OVERRIDE_LOW);
                stats.disabled = !driven(6);
            }
            if (k >= Cut && k < Return - 2)
                stats.quiet += !driven(6);
            if (k == Return - 2 && node.rejoined && stats.disabled && stats.quiet == Return - 2 - Cut) {
                gpio_set_oeover(6, GPIO_OVERRIDE_NORMAL);
                stats.after = driven(6);
            }
        }
        if (!k)
            firstData = now;
        const Wire *inputs[] = {&lane[1][k % Ring], &lane[2][k % Ring], &lane[3][k % Ring]};
        Record &row = capture[k];
        row.us = now - firstData;
        row.queued = queued - SlotWords;
        row.skew = high - low;
        stats.skew = std::max(stats.skew, high - low);
        stats.backlog = std::max(stats.backlog, queued - SlotWords);
        node.step(k, inputs, logical, staging, row);
        for (unsigned j = 0; j < std::size(windows); ++j)
            if (k == windows[j])
                witness[j] = logical;
        // DMA includes FIFO lookahead. Keep R02's three-frame copy guard.
        const unsigned target = k + Hop;
        const auto irq = save_and_disable_interrupts();
        if (words(0) + 3 * Words < target * SlotWords) {
            lane[0][target % Ring] = staging;
            __dmb();
        } else {
            ++stats.txLate;
            row.flags |= Late;
        }
        restore_interrupts(irq);
        const unsigned work = time_us_32() - now;
        row.work = work;
        stats.workUs = std::max(stats.workUs, work);
        stats.workTotal += work;
        stats.slow += work > 666;
        unsigned latency = work + (queued - SlotWords) * 1000000ull / (Words * Rate);
        stats.worstUs = std::max(stats.worstUs, latency);
        ++stats.count;
        if (board && stats.count == Slots)
            return stop(Complete);
    }
    if (now - lastData > (k ? 20000u : 3000000u))
        stop(NoClock);
}

void command(const char *line) {
    char out[560];
    if (!strcmp(line, "info")) {
        std::snprintf(out, sizeof out, "R37 idle %c %s hz=%u", 'A' + board, r37_uid,
                      unsigned(clock_get_hz(clk_sys)));
    } else if (!strcmp(line, "stats")) {
        std::snprintf(out, sizeof out,
                      "R37 %c end=%u slots=%u late=%u pio=%u work=%u worst=%u "
                      "slow=%u localOE=%u "
                      "before=%u disabled=%u quiet=%u after=%u grants=%u stale=%u "
                      "missing=%u invalid=%u played=%u concert=%u "
                      "sum=%u skew=%u backlog=%u duration=%u",
                      'A' + board, unsigned(stats.reason), stats.count, stats.txLate, stats.pio, stats.workUs,
                      stats.worstUs, stats.slow, stats.local, stats.before, stats.disabled, stats.quiet,
                      stats.after, node.grants, node.stale, node.missing, node.rejected, node.played,
                      node.events, stats.workTotal, stats.skew, stats.backlog, capture[Slots - 1].us);
    } else if (!strcmp(line, "R37-Go") && stats.reason == Idle) {
        reply("ARM");
        uart_tx_wait_blocking(uart0);
        arm();
        return;
    } else
        return reply("REJECT");
    reply(out);
}
[[noreturn]] void reboot() {
    stop(Aborted);
    watchdog_reboot(0, 0, 20);
    for (;;)
        tight_loop_contents();
}
} // namespace
int main() {
    timer_hw->dbgpause = 0;
    set_sys_clock_khz(120000, true);
    for (unsigned i : {26u, 27u}) {
        gpio_init(i);
        gpio_pull_up(i);
    }
    busy_wait_ms(1);
    auto first = gpio_get_all();
    busy_wait_ms(1);
    auto code = yd::identify(first, gpio_get_all());
    auto role = yd::roles[code];
    board = role.tx_lane;
    if (board >= 3 || std::memcmp(ids[board], r37_uid, 17))
        reboot();
    uart_init(uart0, 115200);
    gpio_pull_up(yd::uart_rx);
    gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
    gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
    release();
    for (auto &d : dma)
        d = dma_claim_unused_channel(true);
    master = pio_add_program(pio1, &leader_program);
    follower = pio_add_program(pio1, &follower_program);
    listen = pio_add_program(pio1, &listen_program);
    char id[70], line[18];
    std::snprintf(id, sizeof id, "YD role=%c id=%u uid=%s", role.name, code, r37_uid);
    unsigned len = 0;
    watchdog_enable(2500, false);
    auto boot = time_us_64();
    while (time_us_64() - boot < 150000000) {
        watchdog_update();
        if (running)
            step();
        if (!uart_is_readable(uart0))
            continue;
        char c = uart_getc(uart0);
        if (c == 'X')
            reboot();
        if (c == '!') {
            stop(Aborted);
            len = 0;
            reply("IDLE");
        } else if (running)
            continue;
        else if (c == '?') {
            len = 0;
            reply(id);
        } else if (c == '\n') {
            line[len] = 0;
            if (len)
                command(line);
            len = 0;
        } else if (c >= ' ' && c <= '~' && len < sizeof line - 1)
            line[len++] = c;
        else
            len = 0;
    }
    reboot();
}
