#include "hardware/clocks.h"
#include <initializer_list>
// Fixed R02 bench only. Pin assignments, retimed PIO, arm order and DMA
// counter technique from probe-hub/experiments/transport.{pio,hpp}.
#include "pico/stdlib.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/watchdog.h"
#include "hardware/sync.h"
#include "transport.pio.h"
#include "yd_bench.hpp"
#include "usb.hpp"
#include <cstdio>
#include <cstring>

namespace {
using namespace mm;
constexpr const char *ids[] = {"5044187888936B1C", "50447350C057631C", "5044187858B16B0C"};
constexpr unsigned SlotWords = sizeof(Wire) / 4, LaneBytes = sizeof(Wire) * DmaSlots;
static_assert(LaneBytes == 8192);
alignas(LaneBytes) Wire lane[3][DmaSlots];
Wire staging;
Node node;
uint dma[3], master, follower, listen;
int board = -1;
bool running, stress;
uint32_t armedAt, lastData, lastService;
enum Stop { Idle, Complete, Aborted, NoClock, Timeout, LostUSB, Overrun };
struct Measurements {
    uint32_t count, txLate, lost, peakWords, gapUs, workUs, worstUs, pio, spikes;
    Stop reason;
} stats{};
char identity[64];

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
    usb::finished = true;
}
void arm(unsigned lead) {
    stats = {};
    usb::reset();
    node.reset(Board(board), lead);
    for (unsigned k = 0; k <= lead; k++)
        prepare(Board(board), k, lead, lane[0][k]);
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
    armedAt = lastData = lastService = time_us_32();
    pio_set_sm_mask_enabled(pio1, 6, true);
    busy_wait_us_32(5);
    pio_sm_set_enabled(pio1, 0, true);
}
inline uint32_t words(unsigned sm) { return ~dma_channel_hw_addr(dma[sm])->transfer_count; }
inline void peak(uint32_t &dest, uint32_t v) {
    if (v > dest)
        dest = v;
}
void step() {
    const uint32_t now = time_us_32();
    peak(stats.gapUs, now - lastService);
    lastService = now;
    if (now - armedAt > 9000000)
        return stop(Timeout);
    if (!board && !usb::streaming)
        return stop(LostUSB);
    uint32_t a = words(1), b = words(2);
    unsigned k = stats.count;
    if (k == Slots && !board) {
        if (a >= (Slots + 2) * SlotWords)
            return stop(Complete);
    } else {
        const unsigned read = k * SlotWords;
        if (a >= read + SlotWords && b >= read + SlotWords) {
            lastData = now;
            const unsigned queued = (a > b ? a : b) - read;
            peak(stats.peakWords, queued);
            if (queued >= (DmaSlots - 1) * SlotWords) {
                stats.lost += queued / SlotWords;
                return stop(Overrun);
            }
            const unsigned i = k % DmaSlots;
            __dmb();
            node.process(k, lane[1][i], lane[2][i], staging, usb::track.output());
            if (!board)
                usb::track.publish();
            // Optional controlled workload on B only. PWM, display and USB
            // peripherals stay idle on this board. Keep the rendered samples.
            if (stress && k % 120 == 60) {
                ++stats.spikes;
                while (time_us_32() - now < 860)
                    tight_loop_contents();
            }
            const uint32_t target = k + 1 + node.lead;
            // Keep at least three frame times for the bounded 1 KiB copy.
            // TX position includes writes into the FIFO ahead of wire time.
            const auto irq = save_and_disable_interrupts();
            if (words(0) + 3 * Words < target * SlotWords) {
                lane[0][target % DmaSlots] = staging;
                __dmb();
            } else
                ++stats.txLate;
            restore_interrupts(irq);
            const auto finish = time_us_32();
            peak(stats.workUs, finish - now);
            // Includes the observed backlog before service, within one DMA word.
            peak(stats.worstUs, finish - now + (queued - SlotWords) * 1000000ull / (Words * Rate));
            ++stats.count;
            if (stats.count == Slots) {
                if (board)
                    return stop(Complete);
                usb::finished = true;
            }
            return;
        }
    }
    if (now - lastData > (k ? 20000u : 3000000u))
        stop(NoClock);
}

void command(const char *cmd) {
    char out[480];
    if (!strcmp(cmd, "info")) {
        std::snprintf(out, sizeof out, "R02 idle %c %s hz=%u usb=%u", char('A' + board), usb::serial,
                      clock_get_hz(clk_sys), unsigned(usb::streaming));
    } else if (!strcmp(cmd, "stats")) {
        const auto &s = node.stats;
        std::snprintf(out, sizeof out,
                      "R02 %c end=%u slots=%u lead=%u bad=%u lost=%u tx_late=%u on=%u off=%u held=%u "
                      "late_off=%u missing_off=%u gap_us=%u work_us=%u worst_us=%u queued_words=%u "
                      "pio=%u spikes=%u usb_packets=%u usb_gap_us=%u usb_under=%u usb_over=%u usb_bad=%u",
                      'A' + board, unsigned(stats.reason), stats.count, node.lead, s.bad, stats.lost,
                      stats.txLate, s.on, s.off, s.held, s.lateOff, s.missingOff, stats.gapUs, stats.workUs,
                      stats.worstUs, stats.peakWords, stats.pio, stats.spikes, usb::packets, usb::maxGap,
                      usb::track.under, usb::track.over, usb::bad);
    } else if ((!strncmp(cmd, "arm ", 4) || (board == B && !strncmp(cmd, "lag ", 4))) && strlen(cmd) == 5 &&
               cmd[4] >= '1' && cmd[4] <= '3' && (board || (usb::streaming && usb::packets))) {
        reply("ARM");
        uart_tx_wait_blocking(uart0);
        stress = cmd[0] == 'l';
        arm(cmd[4] - '0');
        return;
    } else
        return reply("REJECT");
    reply(out);
}
} // namespace

void bench() {
    for (unsigned i : {26u, 27u}) {
        gpio_init(i);
        gpio_pull_up(i);
    }
    busy_wait_ms(1);
    auto first = gpio_get_all();
    busy_wait_ms(1);
    auto code = yd::identify(first, gpio_get_all());
    auto role = yd::roles[code];
    std::snprintf(identity, sizeof identity, "YD role=%c id=%u uid=%s", role.name, code, usb::serial);
    uart_init(uart0, 115200);
    gpio_pull_up(yd::uart_rx);
    gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
    gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
    if (code != 3 && !std::strcmp(ids[role.tx_lane], usb::serial)) {
        board = role.tx_lane;
        release();
        for (auto &d : dma)
            d = dma_claim_unused_channel(true);
        master = pio_add_program(pio1, &leader_program);
        follower = pio_add_program(pio1, &follower_program);
        listen = pio_add_program(pio1, &listen_program);
        if (!board)
            usb::start();
    }
    watchdog_enable(2000, true);
    char line[20];
    unsigned len = 0;
    for (;;) {
        watchdog_update();
        if (running)
            step();
        if (!board)
            usb::service();
        if (!uart_is_readable(uart0))
            continue;
        char c = uart_getc(uart0);
        if (c == '!') {
            stop(Aborted);
            len = 0;
            reply("IDLE");
        } else if (running)
            continue;
        else if (c == '?') {
            len = 0;
            reply(identity);
        } else if (c == '\n') {
            line[len] = 0;
            if (board >= 0 && len)
                command(line);
            len = 0;
        } else if (c >= ' ' && c <= '~' && len < sizeof line - 1)
            line[len++] = c;
        else
            len = 0;
    }
}
