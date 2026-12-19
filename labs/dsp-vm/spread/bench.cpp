// R22. RP2040-only, no_flash. Transport adapted from audio-buffers 79af7e0
// firmware/bus.cpp and Probe Hub's sync-locked transport.pio. Only TDM and
// the probe UART. The mixer writes an SRAM array, never a playback device.
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "spread.hpp"
#include "transport.pio.h"
#include "yd_bench.hpp"
#include <cstdio>
#include <new>
using namespace spread;
using mm::Rate;
using mm::Words;

extern "C" {
char __uninitialized_ram(r22_uid)[17];
mm::Block capture[Slots - 600];
}
namespace {
constexpr const char *ids[] = {"5044187888936B1C", "50447350C057631C", "5044187858B16B0C"};
constexpr unsigned SlotWords = sizeof(Wire) / 4, LaneBytes = sizeof(Wire) * Ring;
static_assert(LaneBytes == 8192);
alignas(LaneBytes) Wire lane[3][Ring];
Wire staging;
Node node;
uint dma[3], master, follower, listen;
unsigned board;
bool running;
uint32_t armedAt, lastData;
enum Stop { Idle, Complete, Aborted, NoClock, Timeout, Overrun, Withdrawn };
struct {
    unsigned count, txLate, workUs, worstUs, pio, slow, workTotal;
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
    pio_set_sm_mask_enabled(pio1, 7, false);
    release();
    stats.pio = pio1->fdebug;
    for (uint i = 0; i < 3; i++) {
        dma_channel_abort(dma[i]);
        pio_sm_clear_fifos(pio1, i);
    }
    running = false;
    stats.reason = reason;
}
void arm(Mode mode, unsigned width) {
    stats = {};
    new (&node) Node{};
    node.init(board, mode, width);
    for (unsigned k = 0; k < Hop; k++)
        node.prime(k, lane[0][k]);
    for (uint i : {4u, 5u, 6u, 8u, 9u})
        pio_gpio_init(pio1, i);
    pio_sm_set_consecutive_pindirs(pio1, 0, 4, 6, false);
    for (unsigned sm = 1; sm <= 2; sm++) {
        auto cfg = listen_program_get_default_config(listen);
        sm_config_set_in_pins(&cfg, 4 + (board + sm) % 3);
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
    pio_set_sm_mask_enabled(pio1, 6, true);
    busy_wait_us_32(5);
    pio_sm_set_enabled(pio1, 0, true);
}
inline uint32_t words(unsigned sm) { return ~dma_channel_hw_addr(dma[sm])->transfer_count; }
void step() {
    const unsigned now = time_us_32();
    if (now - armedAt > 6000000)
        return stop(Timeout);
    unsigned a = words(1), b = words(2), k = stats.count;
    if (k == Slots) {
        if (a >= (Slots + 2) * SlotWords)
            return stop(Complete);
    } else if (a >= (k + 1) * SlotWords && b >= (k + 1) * SlotWords) {
        lastData = now;
        const unsigned queued = std::max(a, b) - k * SlotWords;
        if (queued >= (Ring - 1) * SlotWords)
            return stop(Overrun);
        __dmb();
        node.process(k, lane[1][k % Ring], lane[2][k % Ring], staging, [] {
            __compiler_memory_barrier();
            auto t = time_us_32();
            __compiler_memory_barrier();
            return t;
        });
        if (!board && k >= 600)
            std::memcpy(capture[k - 600], node.out, sizeof node.out);
        // DMA includes FIFO lookahead. Keep R02's three-frame copy guard.
        const unsigned target = k + Hop;
        const auto irq = save_and_disable_interrupts();
        if (words(0) + 3 * Words < target * SlotWords) {
            lane[0][target % Ring] = staging;
            __dmb();
        } else
            ++stats.txLate;
        restore_interrupts(irq);
        const unsigned work = time_us_32() - now;
        stats.workUs = std::max(stats.workUs, work);
        stats.workTotal += work;
        stats.slow += work > 666;
        unsigned latency = work + (queued - SlotWords) * 1000000ull / (Words * Rate);
        stats.worstUs = std::max(stats.worstUs, latency);
        ++stats.count;
        // First send an invalid return for one whole slot. Release GP6 and
        // stop both listeners while A/B are still running, without a reset.
        if (board == 2 && node.mode == Loss && stats.count == Cut + 1)
            return stop(Withdrawn);
        if (board && stats.count == Slots)
            return stop(Complete);
    }
    if (now - lastData > (k ? 20000u : 3000000u))
        stop(NoClock);
}

void command(const char *line) {
    char out[560];
    if (!strcmp(line, "info")) {
        std::snprintf(out, sizeof out, "R22 idle %c %s hz=%u", 'A' + board, r22_uid,
                      unsigned(clock_get_hz(clk_sys)));
    } else if (!strcmp(line, "stats")) {
        auto &m = node.mix;
        auto &r = node.score.routes;
        std::snprintf(
            out, sizeof out,
            "R22 %c end=%u slots=%u mode=%u width=%u late=%u pio=%u work=%u worst=%u slow=%u total=%u "
            "synth=%u render=%u mix=%u mixing=%u rx=%u receiving=%u missing=%u lost=%u hash=%08x "
            "first=%u,%u,%u peak=%u "
            "clips=%u jump=%u voices=%u active=%u attacks=%u releases=%u stolen=%u ignored=%u retired=%u "
            "sustained=%u",
            'A' + board, unsigned(stats.reason), stats.count, unsigned(node.mode), node.width, stats.txLate,
            stats.pio, stats.workUs, stats.worstUs, stats.slow, stats.workTotal, node.rendering.max,
            node.rendering.total, node.mixing.max, node.mixing.total, node.receiving.max,
            node.receiving.total, node.missing[0] + node.missing[1] + node.missing[2], node.firstLoss,
            unsigned(m.digest), unsigned(m.attack[0]), unsigned(m.attack[1]), unsigned(m.attack[2]),
            unsigned(m.peak), unsigned(m.clips), unsigned(m.jump), node.bank.peak, node.bank.active,
            node.bank.attacks, node.bank.releases, r.stolen, r.ignored, r.stranded, r.sustainCount);
    } else if (strlen(line) == 3 && line[0] >= '0' && line[0] <= '2' && line[1] >= '0' && line[1] <= '1' &&
               line[2] >= '0' && line[2] <= '9') {
        unsigned n = (line[1] - '0') * 10 + line[2] - '0';
        if (!n || n > PerLane)
            return reply("REJECT");
        reply("ARM");
        uart_tx_wait_blocking(uart0);
        arm(Mode(line[0] - '0'), n);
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
    if (board >= 3 || std::memcmp(ids[board], r22_uid, 17))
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
    std::snprintf(id, sizeof id, "YD role=%c id=%u uid=%s", role.name, code, r22_uid);
    unsigned len = 0;
    watchdog_enable(2500, false);
    auto boot = time_us_64();
    while (time_us_64() - boot < 180000000) {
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
