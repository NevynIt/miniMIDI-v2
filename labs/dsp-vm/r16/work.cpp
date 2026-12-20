// The R22 solo job on one M33. Only the slot clock and ring consumers are simulated.
// The same Node, voice kernel, staging copy, mixer and PCM capture run on the chip.
#include "hardware/clocks.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"
#include "trial.hpp"
#include "pico/bootrom.h"
#include "hardware/structs/qmi.h"
#include "traffic.hpp"
#include "meter.hpp"
#include <cstdio>
#include <new>
using namespace spread;
// Bare-metal libstdc++ anchor used by the existing USB engine.
void *__dso_handle = nullptr;

extern bool service_running();
extern void reply(const char *text);
extern void transmit(const void *p, unsigned bytes);
#include "control.inc"
namespace {
Node node;
Wire staging;
alignas(8192) Wire lane[3][Ring];
Block capture[Slots - 600];
struct Record {
    uint16_t work, lag, render, mixer;
} records[Slots];
static_assert(sizeof(Record) == 8 && sizeof(capture) == 172800 && sizeof(Wire) == 1024);
static_assert(mm::Rate == 48000 && Frames == 32 && Slots == 3300 && Hop == 3);
unsigned count = 0;

unsigned stamp() {
    __compiler_memory_barrier();
    unsigned t = time_us_32();
    __compiler_memory_barrier();
    return t;
}
constexpr unsigned due(unsigned k) {
    return ((k + 1) * 2000 + 2) / 3;
} // first us with a complete input slot
// Job begins on receipt of k, targets k+3. Keep the 3-frame copy guard.
bool late(unsigned elapsed, unsigned k) { return elapsed * 6 + 375 >= (k + Hop) * 4000; }
} // namespace

void take(unsigned mhz, unsigned voices) {
    r16::limit = voices;
    unsigned width = (voices + 2) / 3;
    count = 0;
    if ((mhz != 120 && mhz != 150) || !selected || voices < 1 || width > PerLane ||
        !set_sys_clock_khz(mhz * 1000, false)) {
        reply("R33 invalid\n");
        return;
    }
    const unsigned hz = clock_get_hz(clk_sys),
                   khz = frequency_count_khz(CLOCKS_FC0_SRC_VALUE_CLK_SYS);
    new (&node) Node{};
    node.init(0, Solo, width);
    for (unsigned k = 0; k < Hop; ++k)
        node.prime(k, lane[0][k]);
    unsigned missed = 0, slow = 0, worst = 0, total = 0, maxLatency = 0;
    const char *reason = "complete";
    StackWatermark watermark;
    watermark.paint();
    Traffic load;
    load.start(traffic);
    const auto start = stamp();
    for (unsigned k = 0; k < Slots; ++k) {
        if (!service_running() || !r16::good()) {
            reason = "aborted";
            break;
        }
        const unsigned ready = due(k);
        unsigned now;
        do {
            now = stamp();
        } while (now - start < ready);
        const unsigned lag = now - start - ready;
        // R22 stops at seven occupied slots including the one to consume.
        if (lag >= (Ring - 2) * 2000 / 3) {
            reason = "overrun";
            break;
        }
        unsigned renderBegin = node.rendering.total, mixBegin = node.mixing.total;
        node.process(k, lane[1][k % Ring], lane[2][k % Ring], staging, stamp);
        if (k >= 600)
            std::memcpy(capture[k - 600], node.out, sizeof node.out);
        auto irq = save_and_disable_interrupts();
        if (late(stamp() - start, k))
            ++missed;
        else {
            lane[0][(k + Hop) % Ring] = staging;
            __dmb();
        }
        restore_interrupts(irq);
        const unsigned work = stamp() - now;
        worst = std::max(worst, work);
        total += work;
        slow += work > 666;
        maxLatency = std::max(maxLatency, work + lag);
        records[k] = {uint16_t(work), uint16_t(lag), uint16_t(node.rendering.total - renderBegin),
                      uint16_t(node.mixing.total - mixBegin)};
        ++count;
    }
    const auto elapsed = stamp() - start;
    load.stop();
    auto stack = watermark.peak();
    unsigned after = heap();
    if (!r16::good() || after != heapReady)
        reason = "fault";
    if (mhz != 150 && !set_sys_clock_khz(150000, false))
        reason = "clock";
    auto &m = node.mix;
    auto &bank = node.bank;
    char line[896];
    std::snprintf(
        line, sizeof line,
        "R33 end=%s hz=%u khz=%u width=%u slots=%u late=%u work=%u worst=%u slow=%u total=%u "
        "synth=%u render=%u mix=%u mixing=%u hash=%08x first=%u peak=%u clips=%u voices=%u "
        "active=%u attacks=%u releases=%u stolen=%u ignored=%u sustained=%u elapsed=%u "
        "mode=%u text=%u data=%u bus=%u sramWords=%u flashWords=%u hits=%u accesses=%u "
        "stack=%u setup=%u before=%u heap=%u vm=%u program=%u qmi=%08x cmd=%x\n",
        reason, hz, khz, width, count, missed, worst, maxLatency, slow, total, node.rendering.max,
        node.rendering.total, node.mixing.max, node.mixing.total, m.digest, m.attack[0], m.peak,
        m.clips, bank.peak, bank.active, bank.attacks, bank.releases, node.score.routes.stolen,
        node.score.routes.ignored, node.score.routes.sustainCount, elapsed, mode, textFlash,
        dataFlash, traffic, load.moved[0], load.moved[1], load.hits, load.accesses, stack,
        stackSetup, heapBefore, after, unsigned(sizeof(dsp::VM)), unsigned(sizeof(dsp::Program)),
        unsigned(qmi_hw->m[0].timing), unsigned(qmi_hw->m[0].rcmd));
    reply(line);
}

void dump(bool timing) {
    if (timing)
        transmit(records, count * sizeof(Record));
    else
        transmit(capture, (count > 600 ? count - 600 : 0) * sizeof(Block));
}
