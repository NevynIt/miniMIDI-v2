// Offline reference. C++20 with Fixed16 R22, no peripheral or audio interface.
#include "../spread/spread.hpp"
#include "snapshot.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace r70;
using std::array;
constexpr unsigned frames = spread::Slots * block;
static int16_t pcm[frames];
static_assert(block == spread::Frames && spread::Hop == 3 && mm::Rate == rate);

static FILE *output(const char *name, const char *header) {
    auto file = fopen(name, "w");
    assert(file);
    fprintf(file, "%s\n", header);
    return file;
}

// Run the original score once. Sum repeated A/B/C parts as a coherent load
// probe, retaining one copy of each part for the physical digest comparison.
static void music() {
    spread::Score score{};
    score.routes.width = 12;
    spread::Bank parts[3]{};
    unsigned h[16]{}, peak[16]{}, clipped[16]{}, first = 0;
    for (auto &x : h)
        x = spread::Seed;
    for (unsigned k = 0; k < spread::Slots; ++k) {
        int32_t samples[3][block]{};
        if (k >= spread::Hop) {
            spread::Wire w{};
            score.controls(w, k - spread::Hop);
            for (unsigned p = 0; p < 3; ++p)
                parts[p].render(w, p, 1, 12, samples[p]);
        }
        for (unsigned f = 0; f < block; ++f) {
            int sum = 0;
            for (unsigned i = 0; i < 16; ++i) {
                sum += samples[i % 3][f];
                auto value = mm::pcm(sum);
                h[i] = spread::hash(h[i], value);
                clipped[i] += sum != value;
                peak[i] = std::max(peak[i], unsigned(std::abs(sum)));
                if (i == 2) {
                    pcm[k * block + f] = value;
                    if (value && !first)
                        first = k * block + f;
                }
            }
        }
    }
    assert(first == 19297 && peak[2] == 23654 && h[2] == 0x96b9018b && !clipped[2]);
    auto file = output("score.csv", "workers,voiceSlots,peakBeforeClamp,clippedFrames,digest");
    for (unsigned i = 0; i < 16; ++i)
        fprintf(file, "%u,%u,%u,%u,%08x\n", i + 1, 12 * (i + 1), peak[i], clipped[i], h[i]);
    fclose(file);
}

static void inventory() {
    auto file =
        output("discovery.csv", "position,bay,rootChannel,heightAddress,descriptor,read16Us,read64Us");
    // Both flat Bases have four branches. Select and close one full path
    // per probe. One probe byte, four two-byte mux commands, four bytes
    // for a two-byte pointer and the write/read addresses, plus payload.
    unsigned seen = 0, afterSpacer = 0;
    for (unsigned bay = 0; bay < 4; ++bay) {
        unsigned shifted = 0;
        for (unsigned h = 0; h < 4; ++h) {
            unsigned pos = h * 4 + bay;
            assert((0x70 | shifted) == heights[h]);
            assert(!(seen & (1u << pos)));
            seen |= 1u << pos;
            if (h != 1)
                afterSpacer |= 1u << pos;
            fprintf(file, "%u,%u,%u,0x%02x,0x50,%u,%u\n", pos + 1, bay + 1, bay, heights[h], 90 * (13 + 16),
                    90 * (13 + 64));
            shifted = (shifted * 2 + 1) & 7;
        }
        assert(shifted == 7); // A fifth level would repeat 0x77.
    }
    assert(seen == 0xffff && afterSpacer == 0xff0f);
    fclose(file);
}

static void capacity(Stack s, FILE *table) {
    assert(s.valid());
    auto l = s.lane();
    unsigned active = 0;
    for (unsigned i = 0; i < lanes; ++i) {
        unsigned n = s.senders(i);
        active += n;
        // Count bit positions including the guard after the last writer.
        unsigned pos = l.prefix();
        for (unsigned j = 0; j < n; ++j)
            pos += l.worker() + l.gap();
        assert(pos == l.used(n) && pos <= frameBits);
    }
    assert(active == s.returns() && (l.layout == Dedicated || l.used(l.count() + 1) > frameBits));
    assert(s.gateReturns() <= s.gateReturns(true) && s.gateReturns(true) <= active);
    auto start = s.startupMA(), idle = s.runningMA(0), run = s.runningMA(s.pairs()), load = s.clockPF();
    fprintf(table, "%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
            s.workers, s.codecs, s.guard, s.layout, l.count(), s.returns(), s.returns(3), s.inputs(),
            s.gateReturns(), s.gateReturns(true), s.pairs(), s.feeds(), l.grants(), l.ackPackets(), s.ackUs(),
            active ? frameBits - l.used(s.senders(l.numbered())) : frameBits, s.bufferBytes(), start.lo,
            start.hi, idle.lo, idle.hi, run.lo, run.hi, load.lo, load.hi, s.fsPF().lo, s.fsPF().hi,
            minOf(s.workers, 2), minOf(s.workers, 3));
}

static bool unchanged(const Patch &a, const Patch &b) {
    char left[512], right[512];
    return describe(a, Ok, left, sizeof left) && describe(b, Ok, right, sizeof right) &&
           !strcmp(left, right) && a.next == b.next;
}

// Left = real PCM, right = numbered frame tagged by physical source. Pack
// the active returns at their assigned bit offsets, then decode independently.
static uint32_t sample(unsigned id, unsigned frame) {
    return (uint32_t(uint16_t(pcm[frame])) << 16) | ((id * 2111 + frame) & 65535);
}
static unsigned checkRoute(const Patch &p, unsigned frame, unsigned changing, const Patch &reference,
                           bool quiet, unsigned incoming) {
    unsigned used = 0;
    array<uint8_t, frameBits> bits{};
    unsigned stride = 32 + p.stack.guard;
    for (unsigned id = 1; id <= p.stack.codecs; ++id) {
        auto slot = p.find(id);
        if (slot == 8)
            continue;
        auto word = sample(id, frame);
        ++used;
        for (unsigned j = 0; j < 32; ++j) {
            unsigned bit = slot * stride + j;
            assert(bit < frameBits && bits[bit] == 0);
            bits[bit] = 1 + ((word >> (31 - j)) & 1);
        }
    }
    assert(used == reference.active() - unsigned(quiet));
    for (unsigned i = 0; i < p.stack.pairs(); ++i) {
        auto id = i == changing ? incoming : reference.owner[i];
        unsigned value = 0;
        for (unsigned j = 0; j < stride; ++j) {
            unsigned raw = bits[i * stride + j];
            if (j >= 32 || !id)
                assert(!raw);
            else {
                assert(raw);
                value = (value << 1) | (raw - 1);
            }
        }
        if (id)
            assert(value == sample(id, frame));
    }
    return reference.active() - 1;
}

static void exercise(Stack s, unsigned tx, FILE *trace, FILE *totals) {
    Patch p;
    assert(p.reset(s));
    assert(!p.reset({17, 0, 16, 0}) && !p.reset({0, 1, 256, 1}) && !p.reset({8, 9, 16, 1}));
    auto cap = s.pairs();
    for (unsigned i = 1; i <= cap; ++i)
        assert(p.select(i) == Ok);
    assert(p.select(0) == Invalid && p.select(s.codecs + 1) == Invalid);
    unsigned covered = (1u << cap) - 1, swaps = 0, good = 0, gap = quietFrames(tx);
    // Rotate in every idle codec, then bring back the original set.
    if (s.codecs > cap) {
        for (unsigned step = 0; step < s.codecs; ++step) {
            unsigned in = (step + cap) % s.codecs + 1;
            unsigned slot = step % cap;
            Patch ref = p;
            unsigned old = ref.owner[slot];
            assert(p.select(in) == Full && unchanged(ref, p));
            assert(p.select(in, old) == Ok && p.index == slot);
            unsigned id = p.serial;
            assert(p.select(in, old) == Busy);
            assert(p.arm(id, true, gap, tx) == Stale);
            assert(p.released(id - 1, true) == Stale && p.owner[slot] == old);
            Patch lost = p;
            assert(lost.released(id, false) == Blocked && lost.phase == Held);
            assert(lost.select(in) == Busy && lost.arm(id, true, gap, tx) == Stale && lost.find(in) == 8);
            unsigned begin = (640 + step * 16) * block;
            for (unsigned t = begin - block; t < begin; ++t)
                good += checkRoute(p, t, slot, ref, false, old);
            assert(p.released(id, true) == Ok && !p.owner[slot]);
            assert(p.arm(id - 1, true, gap, tx) == Stale && p.arm(id, true, gap - 32, tx) == Invalid);
            assert(p.arm(id, true, gap + 1, tx) == Invalid && !p.owner[slot]);
            lost = p;
            assert(lost.arm(id, false, gap, tx) == Blocked && !lost.owner[slot] && lost.phase == Held);
            for (unsigned t = begin; t < begin + gap; ++t)
                good += checkRoute(p, t, slot, ref, true, 0);
            assert(p.arm(id, true, gap, tx) == Ok && p.find(old) == 8 && p.find(in) == slot);
            for (unsigned t = begin + gap; t < begin + gap + block; ++t)
                good += checkRoute(p, t, slot, ref, false, in);
            covered |= 1u << (in - 1);
            ++swaps;
            fprintf(trace, "%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", s.workers, s.codecs, s.guard, tx, id, slot,
                    old, in, begin, begin + gap, (cap - 1) * (gap + 2 * block));
        }
    }
    auto retired = p.owner[0];
    assert(p.select(0, retired) == Ok && p.released(p.serial, true) == Ok);
    assert(p.arm(p.serial, true, gap, tx) == Ok && p.active() == cap - 1);
    assert(p.select(retired) == Ok && p.owner[0] == retired);
    assert(covered == (1u << s.codecs) - 1 && p.active() == cap);
    fprintf(totals, "%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,0\n", s.workers, s.codecs, s.guard, tx, cap, s.codecs,
            swaps, swaps, 2 * swaps, swaps ? gap : 0, good);
}

int main() {
    inventory();
    music();
    auto table = output(
        "capacity.csv",
        "compute,audio,guardBits,layout,workersPerLane,returns4,returns3,inputs4,"
        "gateReturns,gateReturnsNoPCM,duplex,playbackOnly,grantPacketsPerLane,ackPacketsPerWorker,i2cAckUs,"
        "freeBitsBusiest,doubleBufferBytes,startLoMA,startHiMA,noCodecLoMA,noCodecHiMA,runLoMA,runHiMA,"
        "clockLoPF,clockHiPF,fsLoPF,fsHiPF,dedicated3,dedicated4");
    auto trace = output(
        "trace.csv",
        "compute,audio,guardBits,transactions,ticket,slot0,old,new,offFrame,onFrame,continuousPairFrames");
    auto totals =
        output("swaps.csv", "compute,audio,guardBits,transactions,slots,selected,fullRefusals,swaps,"
                            "heldFaults,gapFrames,continuousPairFrames,wrongFrames");
    for (unsigned guard : {0, 1, 8, 16, 24, 32}) {
        for (unsigned layout : {Dense, Status, Message, Numbered, Dedicated}) {
            for (unsigned n = 1; n <= 5; ++n)
                capacity({n, 0, guard, layout}, table);
            for (unsigned n = 0; n <= 16; ++n)
                capacity({n, 16 - n, guard, layout}, table);
        }
        for (unsigned n : {0, 8})
            for (unsigned tx : {1, 4})
                exercise({n, 16 - n, guard, Dense}, tx, trace, totals);
    }
    fclose(table);
    fclose(totals);
    fclose(trace);
    puts("R70 · R22 exact, 660 fits, 24 codec runs, all inventory IDs selectable");
}
