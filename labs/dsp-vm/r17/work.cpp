// Device-only, RAM-only harness. The Studio overlay uses this same loader.
// One R16 slot clock, staging ring, render and capture. No physical I/O except CDC.
#include "hardware/clocks.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"
#include "score.hpp"
#include "program.hpp"
#include "media.hpp"
#include "meter.hpp"
#include <cstdio>
#include <new>
using namespace spread;
extern bool service_running();
extern void reply(const char *);
extern void drain();
extern void transmit(const void *, unsigned);
namespace {
Node node;
Wire staging;
alignas(8192) Wire lane[3][Ring];
Block capture[Slots - 600];
struct Record {
    uint16_t work, lag, render, mixer, change;
} records[Slots];
static_assert(sizeof(Record) == 10 && sizeof(capture) == 172800 && sizeof(Wire) == 1024);
static_assert(mm::Rate == 48000 && Frames == 32 && Slots == 3300 && Hop == 3);
unsigned count, mode = r17::End;
unsigned stamp() {
    __compiler_memory_barrier();
    auto t = time_us_32();
    __compiler_memory_barrier();
    return t;
}
constexpr unsigned due(unsigned k) { return ((k + 1) * 2000 + 2) / 3; }
bool late(unsigned elapsed, unsigned k) { return elapsed * 6 + 375 >= (k + Hop) * 4000; }
} // namespace
void select_trial(const char *cmd) {
    mode = r17::End;
    if (*cmd == '+')
        return reply(medium::append(cmd + 1));
    if (!medium::ready())
        return reply("R17 no card\n");
    if (!std::strcmp(cmd, "HANG")) {
        using namespace r17;
        bank.clear();
        if (bank.stage(Hang, 0) != Ok || bank.select(0) != Ok)
            return reply("R17 fault\n");
        reply("R17 entered watchdog trial\n");
        drain();
        U op[6]{};
        unsigned env = 0;
        int32_t sum[32]{};
        render(op, env, false, sum);
        return reply("R17 unexpected return\n");
    }
    if (!*cmd || cmd[1] || *cmd < '0' || *cmd >= '0' + r17::End)
        return reply("R17 invalid\n");
    mode = *cmd - '0';
    reply("R17 ready\n");
}
void take(unsigned mhz, unsigned width) {
    count = 0;
    if (mhz != 150 || mode >= r17::End || width < 6 || width > PerLane || clock_get_hz(clk_sys) != 150000000)
        return reply("R17 invalid\n");
    const auto khz = frequency_count_khz(CLOCKS_FC0_SRC_VALUE_CLK_SYS);
    new (&node) Node{};
    node.init(0, Solo, width);
    for (unsigned k = 0; k < Hop; k++)
        node.prime(k, lane[0][k]);
    r17::Program program;
    StackWatermark water;
    water.paint();
    unsigned begin = stamp();
    if (!program.begin(mode))
        return reply("R17 load failed\n");
    unsigned load = stamp() - begin, worst = 0, slow = 0, missed = 0, total = 0, worstStage = 0,
             worstSwap = 0;
    const char *reason = "complete";
    const auto start = stamp();
    for (unsigned k = 0; k < Slots; k++) {
        if (!service_running() || !program.ok) {
            reason = "aborted";
            break;
        }
        const unsigned ready = due(k);
        unsigned now;
        do {
            now = stamp();
        } while (now - start < ready);
        const unsigned lag = now - start - ready;
        if (lag >= (Ring - 2) * 2000 / 3) {
            reason = "overrun";
            break;
        }
        const unsigned changes = program.changes;
        program.tick(k);
        unsigned cost = stamp() - now;
        if (changes != program.changes)
            worstSwap = std::max(worstSwap, cost);
        if (k == 1188 || k == 1888 || k == 1201)
            worstStage = std::max(worstStage, cost);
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
        records[k] = {uint16_t(work), uint16_t(lag), uint16_t(node.rendering.total - renderBegin),
                      uint16_t(node.mixing.total - mixBegin), uint16_t(cost)};
        ++count;
    }
    auto elapsed = stamp() - start, stack = water.peak();
    auto &m = node.mix;
    char line[700];
    std::snprintf(line, sizeof line,
                  "R17 end=%s hz=%u khz=%u width=%u slots=%u late=%u work=%u slow=%u total=%u "
                  "synth=%u render=%u hash=%08x first=%u peak=%u clips=%u voices=%u "
                  "elapsed=%u mode=%u stack=%u load=%u stage=%u swap=%u changes=%u refused=%u "
                  "start=%u last=%u fn=%08x loader=%u\n",
                  reason, clock_get_hz(clk_sys), unsigned(khz), width, count, missed, worst, slow, total,
                  node.rendering.max, node.rendering.total, unsigned(m.digest), unsigned(m.attack[0]),
                  unsigned(m.peak), unsigned(m.clips), node.bank.peak, elapsed, mode, stack, load, worstStage,
                  worstSwap, program.changes, program.refused, program.first, program.last,
                  unsigned(uintptr_t(r17::bank.slots[r17::bank.active].call)), unsigned(sizeof r17::bank));
    reply(line);
}
void dump(bool timing) {
    if (timing)
        transmit(records, count * sizeof(Record));
    else
        transmit(capture, (count > 600 ? count - 600 : 0) * sizeof(Block));
}
