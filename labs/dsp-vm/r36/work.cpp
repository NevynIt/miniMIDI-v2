// Device-only RAM trial. USB CDC control and digital capture. No GPIO or sound device.
#include "hardware/clocks.h"
#include "hardware/structs/systick.h"
#include "hardware/sync.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "meter.hpp"
#include "traffic.hpp"
#include "pool.hpp"
#include "workspace.hpp"
#include "phrase.hpp"
#include <cstdio>
#include <new>
void *__dso_handle = nullptr;
extern bool service_running();
extern void reply(const char *);
extern void transmit(const void *, unsigned);
extern "C" const uint8_t payload36[];
extern "C" const r35::Directory directory36;
extern "C" const uint32_t expected36;
alignas(1024) uint8_t r35::arena[r35::Page * r35::Pages];
namespace {
r35::Pool pool;
alignas(dsp::PoolTrial) uint8_t scratch[sizeof(dsp::PoolTrial)];
unsigned limit36;
bool six36, fault;
const r35::Binding *bound;
void invoke36(Word35 *op, unsigned &env, bool down, int32_t *sum) {
    if (bound->call(op, env, down, sum, scratch) != 32)
        fault = true;
}
} // namespace
#include "trial.hpp"
using namespace spread;
namespace {
constexpr unsigned Mask = 0xffffff, Trials = 100;
struct VoiceBlock {
    int32_t sum[32];
    Phrase state;
};
struct Setup {
    unsigned overhead, open, native, denied, compact33, load, first, share, compact37, resume, fix, unload,
        compact63, after63, split, splitVM, parked, relocated;
};
struct Job {
    uint16_t work, lag, synth, mix;
};
union Samples {
    Block pcm[Slots - 600];
    VoiceBlock blocks[4 * 160];
    Samples() {}
} buf;
union Times {
    Setup setup[Trials];
    Job jobs[Slots];
    unsigned cycles[4 * 160];
} times;
static_assert(sizeof(VoiceBlock) == 216 && sizeof(Setup) == 18 * 4 && sizeof(Job) == 8);
static_assert(mm::Rate == 48000 && Frames == 32 && Slots == 3300 && Hop == 3);
static_assert(sizeof scratch == 9256 && sizeof pool == 252 && sizeof(r35::Directory) == 764);
Node node;
Wire staging;
alignas(8192) Wire lane[3][Ring];
unsigned traceSize, pcmSize;
bool ready, verified;
unsigned stamp() {
    __compiler_memory_barrier();
    auto t = time_us_32();
    __compiler_memory_barrier();
    return t;
}
unsigned tick() {
    __compiler_memory_barrier();
    auto c = systick_hw->cvr;
    __compiler_memory_barrier();
    return c;
}
unsigned since(unsigned t) { return (t - tick()) & Mask; }
void report(const char *type, unsigned bus, const Traffic &load, unsigned elapsed, unsigned stack, unsigned n,
            unsigned khz, unsigned calibration, unsigned sum) {
    char msg[384];
    snprintf(msg, sizeof msg,
             "R36 end=%s bus=%u hz=%u khz=%u ticks=%u elapsed=%u ram=%u flash=%u stack=%u n=%u hash=%08x "
             "trace=%u pcm=%u\n",
             type, bus, clock_get_hz(clk_sys), khz, calibration, elapsed, load.moved[0], load.moved[1], stack,
             n, sum, traceSize, pcmSize);
    reply(msg);
}
bool open(bool kit) {
    pool = {};
    return pool.open(payload36, &directory36, expected36, kit) == r35::Ok;
}
bool voice(unsigned i, unsigned block, Phrase &v, VoiceBlock &out) {
    out = {};
    if (pool.bound[i].call(v.op, v.env, v.gate(block), out.sum, scratch) != 32)
        return false;
    out.state = v;
    return true;
}
// Repeat exactly the R35 sequence, with the disjoint regions parked for editing.
bool runSetup(Setup &r, unsigned &checksum) {
    auto t = tick();
    r.overhead = since(t);
    t = tick();
    if (!open(true))
        return false;
    r.open = since(t);
    if (pool.reserve(9, 3))
        return false;
    t = tick();
    if (pool.select(15))
        return false;
    r.native = since(t);
    for (unsigned i = 10; i < 20; i++)
        if (pool.reserve(i, i < 19 ? 6 : 4))
            return false;
    if (pool.select(47) != r35::Full)
        return false;
    for (unsigned i = 9; i < 20; i += 2)
        if (pool.reserve(i, 0))
            return false;
    Phrase v;
    v.reset();
    for (unsigned i = 0; i < 17; i++)
        if (!voice(1, i, v, buf.blocks[i]))
            return false;
    t = tick();
    if (pool.select(47) != r35::Fragmented)
        return false;
    r.denied = since(t);
    auto all = tick();
    t = tick();
    if (pool.compact() || pool.moved != 33)
        return false;
    r.compact33 = since(t);
    t = tick();
    if (pool.select(47))
        return false;
    r.load = since(t);
    t = tick();
    if (!voice(5, 17, v, buf.blocks[17]))
        return false;
    r.first = since(t);
    r.parked = since(all);
    t = tick();
    if (pool.select(255))
        return false;
    r.share = since(t);
    for (unsigned i = 18; i < 43; i++)
        if (!voice(5, i, v, buf.blocks[i]))
            return false;
    if (pool.reserve(10, 0))
        return false;
    all = tick();
    t = tick();
    if (pool.compact() || pool.moved != 37 || pool.patched != 30)
        return false;
    r.compact37 = since(t);
    t = tick();
    if (!voice(5, 43, v, buf.blocks[43]))
        return false;
    r.resume = since(t);
    r.relocated = since(all);
    t = tick();
    pool.bind();
    r.fix = since(t);
    for (unsigned i = 44; i < 112; i++)
        if (!voice(5, i, v, buf.blocks[i]))
            return false;
    t = tick();
    if (pool.select(15))
        return false;
    r.unload = since(t);
    for (unsigned i = 112; i < 160; i++)
        if (!voice(1, i, v, buf.blocks[i]))
            return false;
    auto h = r35::digest(buf.blocks, 160 * sizeof(VoiceBlock));
    if (checksum && h != checksum)
        return false;
    checksum = h;
    // Force an overlapping move by exactly one page, with the entire rest occupied.
    if (!open(true) || pool.reserve(9, 1) || pool.select(255) || pool.reserve(10, 47) || pool.reserve(9, 0))
        return false;
    t = tick();
    if (pool.compact() || pool.moved != 63)
        return false;
    r.compact63 = since(t);
    Phrase again = buf.blocks[42].state;
    VoiceBlock trial;
    t = tick();
    if (!voice(5, 43, again, trial))
        return false;
    r.after63 = since(t);
    if (std::memcmp(&trial, &buf.blocks[43], sizeof trial))
        return false;
    for (unsigned j = 16 * 1024; j < 65536; j++)
        if (r35::arena[j] != 10)
            return false;
    if (!open(false))
        return false;
    t = tick();
    if (pool.select(15))
        return false;
    r.split = since(t);
    t = tick();
    if (pool.select(255))
        return false;
    r.splitVM = since(t);
    return true;
}
void micro(char mode, unsigned bus, unsigned khz, unsigned calibration) {
    StackWatermark water;
    water.paint();
    Traffic load;
    unsigned checksum = 0, n = 0;
    bool ok = true;
    load.start(bus);
    auto begin = stamp();
    if (mode == 'S') {
        while (n < Trials && ok) {
            ok = service_running() && runSetup(times.setup[n], checksum);
            n++;
        }
        traceSize = n * sizeof(Setup);
        pcmSize = 160 * sizeof(VoiceBlock);
    } else {
        ok = open(true) && !pool.select(255);
        unsigned first = mode == 'N' ? 0 : 4;
        for (unsigned j = 0; j < 4 && ok; j++) {
            Phrase v;
            v.reset();
            for (unsigned k = 0; k < 160 && ok; k++) {
                if (!(k % 16) && !service_running()) {
                    ok = false;
                    break;
                }
                auto t = tick();
                ok = voice(j + first, k, v, buf.blocks[n]);
                times.cycles[n++] = since(t);
            }
        }
        traceSize = n * sizeof(unsigned);
        pcmSize = n * sizeof(VoiceBlock);
        checksum = r35::digest(buf.blocks, pcmSize);
    }
    auto elapsed = stamp() - begin;
    load.stop();
    if (!ok) {
        traceSize = pcmSize = 0;
        return reply("R36 aborted\n");
    }
    report("complete", bus, load, elapsed, water.peak(), n, khz, calibration, checksum);
}
constexpr unsigned due(unsigned k) { return ((k + 1) * 2000 + 2) / 3; }
bool late(unsigned elapsed, unsigned k) { return elapsed * 6 + 375 >= (k + Hop) * 4000; }
void score(unsigned entry, unsigned bus, unsigned voices, unsigned khz) {
    StackWatermark water;
    water.paint();
    if (!open(true) || pool.select(255))
        return reply("R36 link failed\n");
    pool.running = true;
    bound = &pool.bound[entry];
    limit36 = voices;
    six36 = entry % 4 == 1;
    fault = false;
    new (&node) Node{};
    node.init(0, Solo, (voices + 2) / 3);
    for (unsigned k = 0; k < Hop; k++)
        node.prime(k, lane[0][k]);
    Traffic load;
    unsigned count = 0, missed = 0;
    const char *why = "complete";
    load.start(bus);
    const auto start = stamp();
    for (unsigned k = 0; k < Slots; k++) {
        if (!service_running()) {
            why = "aborted";
            break;
        }
        auto deadline = due(k);
        unsigned now;
        do {
            now = stamp();
        } while (now - start < deadline);
        auto lag = now - start - deadline;
        if (lag >= (Ring - 2) * 2000 / 3) {
            why = "overrun";
            break;
        }
        unsigned renderBegin = node.rendering.total, mixBegin = node.mixing.total;
        node.process(k, lane[1][k % Ring], lane[2][k % Ring], staging, stamp);
        if (k >= 600)
            std::memcpy(buf.pcm[k - 600], node.out, sizeof node.out);
        auto irq = save_and_disable_interrupts();
        if (late(stamp() - start, k))
            ++missed;
        else {
            lane[0][(k + Hop) % Ring] = staging;
            __dmb();
        }
        restore_interrupts(irq);
        auto work = stamp() - now;
        if (work > 65535 || fault) {
            why = "fault";
            break;
        }
        times.jobs[k] = {uint16_t(work), uint16_t(lag), uint16_t(node.rendering.total - renderBegin),
                         uint16_t(node.mixing.total - mixBegin)};
        count++;
    }
    auto elapsed = stamp() - start;
    load.stop();
    pool.running = false;
    traceSize = count * sizeof(Job);
    pcmSize = count >= 600 ? (count - 600) * sizeof(Block) : 0;
    char msg[384];
    snprintf(msg, sizeof msg,
             "R36 end=%s bus=%u hz=%u khz=%u elapsed=%u ram=%u flash=%u stack=%u n=%u hash=%08x trace=%u "
             "pcm=%u late=%u peak=%u voices=%u root=%u\n",
             why, bus, clock_get_hz(clk_sys), khz, elapsed, load.moved[0], load.moved[1], water.peak(), count,
             node.mix.digest, traceSize, pcmSize, missed, node.bank.peak, voices, entry);
    reply(msg);
}
bool proof() {
    auto irq = save_and_disable_interrupts();
    rom_connect_internal_flash();
    rom_flash_exit_xip();
    rom_flash_flush_cache();
    rom_flash_enter_cmd_xip();
    restore_interrupts(irq);
    auto p = reinterpret_cast<const volatile uint8_t *>(XIP_BASE);
    unsigned h = 2166136261;
    for (unsigned i = 0; i < 32768; i++)
        h = (h ^ p[i]) * 16777619u;
    return h == 0x6cf4f3d9;
}
} // namespace
void benchmark(const char *cmd) {
    traceSize = pcmSize = 0;
    if (!strcmp(cmd, "X")) {
        verified = proof();
        return reply(verified ? "R36 verified\n" : "R36 mismatch\n");
    }
    if (!ready) {
        if (!open(true) || (systick_hw->csr & 3))
            return reply("R36 init\n");
        new (scratch) dsp::PoolTrial{};
        systick_hw->rvr = Mask;
        systick_hw->cvr = 0;
        systick_hw->csr = 5;
        ready = true;
    }
    auto n = strlen(cmd);
    if (n < 2 || cmd[1] < '0' || cmd[1] > '3' || clock_get_hz(clk_sys) != 150000000)
        return reply("R36 invalid\n");
    unsigned bus = cmd[1] - '0';
    if ((bus & 2) && !verified)
        return reply("R36 locked\n");
    auto khz = frequency_count_khz(CLOCKS_FC0_SRC_VALUE_CLK_SYS);
    auto at = stamp(), t = tick();
    while (stamp() - at < 1000) {
    }
    auto calibration = since(t);
    if (calibration < 149500 || calibration > 150500)
        return reply("R36 clock\n");
    if (n == 2 && strchr("SNV", cmd[0]))
        return micro(cmd[0], bus, khz, calibration);
    if (n == 4 && strchr("0145", cmd[0]) && cmd[2] >= '0' && cmd[2] <= '4' && cmd[3] >= '0' &&
        cmd[3] <= '9') {
        unsigned voices = (cmd[2] - '0') * 10 + cmd[3] - '0';
        if (voices >= 1 && voices <= Voices)
            return score(cmd[0] - '0', bus, voices, khz);
    }
    reply("R36 invalid\n");
}
void dump(bool timing) {
    if (timing)
        transmit(&times, traceSize);
    else
        transmit(&buf, pcmSize);
}
