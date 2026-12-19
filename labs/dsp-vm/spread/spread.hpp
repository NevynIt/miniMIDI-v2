#pragma once
#include "dsp/program.hpp"
#include "wire.hpp" // R02, including the 32 x 16-channel DMA image and checksums
#include <algorithm>
#include <cstring>

namespace spread {
using mm::Block;
using mm::Frames;
using mm::Wire;
constexpr unsigned Lead = mm::DefaultLead, Hop = Lead + 1, Ring = 8;
constexpr unsigned PerLane = 16, Voices = PerLane * 3, Slots = 3300, Cut = 2100;
static_assert(Frames == 32 && mm::Rate == 48000 && Hop == 3 && Ring > Hop);
enum Mode { Solo, Split, Loss };

// Fixed, bounded trial. The issuing instrument tags a press BEFORE fan-out.
// A gate-off retains its tag for the entire tail. No pitch-based worker lookup.
struct Gate {
    uint16_t tag = 0;
    uint8_t key = 0, velocity = 0;
    unsigned id() const { return tag & 0x7fff; }
    bool down() const { return tag && !(tag & 0x8000); }
};
struct Binding : Gate {
    uint16_t until = 0;
    bool sustained = false;
};
struct Dispatcher {
    Binding slot[Voices]{};
    unsigned width = 0, serial = 0, cursor = 0, stolen = 0, stranded = 0, ignored = 0;
    unsigned on[3]{}, off[3]{}, sustainCount = 0, peak = 0;
    bool pedal = false, live[3]{true, true, true};

    void expire(unsigned t) {
        for (unsigned i = 0; i < width * 3; ++i)
            if (slot[i].until && slot[i].until <= t)
                slot[i] = {};
    }
    void retire(unsigned board) {
        live[board] = false;
        for (unsigned i = board; i < width * 3; i += 3) {
            stranded += slot[i].id() != 0;
            slot[i] = {};
        }
    }
    unsigned press(unsigned key, unsigned velocity) {
        // Stripe across A,B,C. Prefer free, then releasing, then oldest held.
        unsigned best = Voices;
        const unsigned n = width * 3;
        for (unsigned step = 0, i = cursor; step < n; ++step, i = i + 1 == n ? 0 : i + 1) {
            if (!live[i % 3])
                continue;
            const auto &v = slot[i];
            if (!v.tag) {
                best = i;
                break;
            }
            if (best == Voices || v.down() < slot[best].down() ||
                (v.down() == slot[best].down() && v.id() < slot[best].id()))
                best = i;
        }
        if (best == Voices || serial == 0x7fff || key < 48 || key > 84 || !velocity || velocity > 127)
            return 0;
        stolen += slot[best].tag != 0;
        slot[best] = {{uint16_t(++serial), uint8_t(key), uint8_t(velocity)}, 0, false};
        cursor = (best + 1) % n;
        ++on[best % 3];
        return serial;
    }
    void lift(unsigned t, unsigned id) {
        for (unsigned i = 0; i < width * 3; ++i) {
            auto &v = slot[i];
            if (v.tag != id || !id || v.sustained)
                continue;
            ++off[i % 3];
            if (pedal) {
                v.sustained = true;
                ++sustainCount;
            } else {
                v.tag |= 0x8000;
                v.until = t + 64;
            }
            return;
        }
        ++ignored; // Stolen or retired. Never release its replacement.
    }
    void sustain(unsigned t, bool value) {
        pedal = value;
        if (!value)
            for (auto &v : slot)
                if (v.sustained) {
                    v.tag |= 0x8000;
                    v.sustained = false;
                    v.until = t + 64;
                }
    }
};

// A stamp is the on-wire slot, as in R02. This experimental channel map
// replaces the R02 instrument and routing. Each worker reads one gate channel.
// Four of sixteen channels have meaning in this fixed experiment. Sum
// each run of 12 zeros in one step and still check every padding word.
// x <= 1+128*65535. Even 512 additions of that bound fit uint32_t.
inline uint32_t checkedSlot(const Wire &w, uint32_t &padding) {
    uint32_t x = 1, y = 0;
    padding = 0;
    for (unsigned f = 0; f < Frames; ++f) {
        const auto *row = w.data[f];
        if (f < 30) {
            x += row[0] >> 16;
            y += x;
        } // skip checksum field
        x += uint16_t(row[0]);
        y += x;
        x += row[1] >> 16;
        y += x;
        x += uint16_t(row[1]);
        y += x * 13;
        padding |= row[2] | row[3] | row[4] | row[5] | row[6] | row[7];
    }
    return ((y % 65521u) << 16) | (x % 65521u);
}
inline uint32_t checksum(const Wire &w, uint32_t &padding) {
#ifdef R22_GENERIC
    padding = 0;
    return w.check();
#else
    return checkedSlot(w, padding);
#endif
}
inline void seal(Wire &w, unsigned board, unsigned k, unsigned colour) {
    w.set(0, 0, 0x2200 + board);
    w.put32(1, 0, k);
    w.set(3, 0, colour);
    uint32_t padding;
    w.put32(30, 0, checksum(w, padding));
}
inline bool valid(const Wire &w, unsigned board, unsigned k) {
    uint32_t padding;
    return w.get(0, 0) == 0x2200 + board && w.read32(1, 0) == k && w.read32(30, 0) == checksum(w, padding) &&
           !padding;
}
inline unsigned curve(unsigned t) {
    // All operators receive the same triangular CC74 sweep in this slot.
    unsigned x = (t / 3) & 255;
    return x < 128 ? x : 255 - x;
}
struct Score {
    Dispatcher routes;
    unsigned ids[Voices + 6]{};
    void step(unsigned t) {
        auto &r = routes;
        const unsigned n = 3 * r.width;
        r.expire(t);
        auto chord = [&](unsigned count) {
            for (unsigned i = 0; i < count; ++i)
                ids[i] = r.press(48 + (i * 7) % 37, 92 + i % 29);
        };
        auto release = [&](unsigned count) {
            for (unsigned i = 0; i < count; ++i)
                r.lift(t, ids[i]);
        };
        switch (t) {
        case 600: // R02's first D, now in exact unison on three owners.
            for (unsigned i = 0; i < 3; i++)
                ids[i] = r.press(62, 107);
            break;
        case 670:
            r.sustain(t, true);
            break;
        case 690:
            r.lift(t, ids[0]);
            break;
        case 710:
            r.lift(t, ids[1]);
            break;
        case 740:
            r.sustain(t, false);
            break;
        case 840:
            r.lift(t, ids[2]);
            break;
        case 1100:
            chord(n);
            break;
        case 1350: // Steal a held key, then hit it again.
            ids[n] = r.press(48, 121);
            break;
        case 1360:
            r.lift(t, ids[0]);
            break;
        case 1410:
            r.lift(t, ids[1]);
            break;
        case 1420:
            ids[n + 1] = r.press(72, 113);
            break; // prefer a release
        case 1550:
            for (unsigned i = 2; i < n + 2; i++)
                r.lift(t, ids[i]);
            break;
        case 1900:
            r.cursor = 0;
            chord(3);
            break; // repeat from A, leave C held at the cut
        case 2000:
            r.sustain(t, true);
            break;
        case 2040:
            r.lift(t, ids[0]);
            break;
        case 2180:
            r.lift(t, ids[1]);
            r.lift(t, ids[2]);
            break;
        case 2220:
            r.sustain(t, false);
            break;
        case 2400:
            chord(2 * r.width);
            break; // fits the two surviving boards
        case 2840:
            release(2 * r.width);
            break;
        }
        unsigned peak = 0;
        for (unsigned i = 0; i < n; ++i)
            peak += r.slot[i].id() != 0;
        r.peak = std::max(peak, r.peak);
    }
    void controls(Wire &w, unsigned t) {
        step(t);
        w = {};
        for (unsigned i = 0; i < routes.width * 3; ++i) {
            const Gate &v = routes.slot[i];
            w.set(2 * (i / 3), 1 + i % 3, v.tag);
            w.set(2 * (i / 3) + 1, 1 + i % 3, (v.key << 8) | v.velocity);
        }
        seal(w, 0, t, curve(t));
    }
};

// Same Fixed16 two-operator native as the DSP-VM 'native fm2' instruction.
// Per-lane maximum 16 * 127 * 14 = 28448. Widen all three before clipping.
struct Voice {
    dsp::Word op[6]{};
    unsigned id = 0, env = 0;
    void play(Gate v, unsigned colour, int32_t *sum) {
        if (!v.id() || v.key < 48 || v.key > 84 || v.velocity > 127) {
            id = env = 0;
            return;
        }
        if (v.id() != id) {
            if (!v.down())
                return;
            // Phase increments for C3..C6 at 48 kHz, from R02 music.hpp.
            static constexpr unsigned step[] = {
                11704930, 12400941, 13138339, 13919586, 14747287, 15624207, 16553270, 17537579,
                18580418, 19685267, 20855814, 22095965, 23409859, 24801882, 26276679, 27839171,
                29494575, 31248413, 33106541, 35075158, 37160835, 39370534, 41711627, 44191930,
                46819719, 49603764, 52553357, 55678342, 58989149, 62496826, 66213081, 70150316,
                74321671, 78741067, 83423255, 88383859, 93639437};
            id = v.id();
            env = 0;
            op[0] = op[3] = 0;
            op[1] = step[v.key - 48];
            op[4] = op[1] * 2;
            op[2] = v.velocity * 14;
        }
        op[5] = colour * 90;
        auto fm = dsp::native(7)->group;
        for (unsigned j = 0; j < Frames; ++j) {
            env = v.down() ? std::min(2048u, env + 32) : env ? env - 1 : 0;
            sum[j] += (int(fm(0, op)) * int(env)) >> 11;
        }
    }
};

struct Bank {
    Voice voices[Voices]{};
    unsigned active = 0, peak = 0, attacks = 0, releases = 0;
    bool down[Voices]{};
    void one(unsigned i, Gate gate, unsigned colour, int32_t *sum) {
        const auto old = voices[i].id;
        if (gate.down() && gate.id() != old)
            ++attacks;
        if (down[i] && gate.id() == old && !gate.down())
            ++releases;
        down[i] = gate.down();
        voices[i].play(gate, colour, sum);
        active += voices[i].env > 0;
    }
    void render(const Wire &w, unsigned first, unsigned count, unsigned width, int32_t *sum) {
        active = 0;
        for (unsigned lane = first; lane < first + count; ++lane)
            for (unsigned i = 0; i < width; ++i) {
                unsigned note = w.get(2 * i + 1, 1 + lane);
                one(3 * i + lane, {w.get(2 * i, 1 + lane), uint8_t(note >> 8), uint8_t(note)}, w.get(3, 0),
                    sum);
            }
        peak = std::max(peak, active);
    }
};

inline uint32_t hash(uint32_t h, int16_t sample) { return (h ^ uint16_t(sample)) * 16777619u; }
constexpr uint32_t Seed = 2166136261u;
struct Mix {
    uint32_t digest = Seed, clips = 0, peak = 0, jump = 0;
    int previous = 0;
    uint32_t attack[3]{};
    void sum(const int32_t *local, const Block &b, const Block &c, mm::Sample *out) {
        for (unsigned i = 0; i < Frames; ++i) {
            const int value = local[i] + b[i] + c[i];
            out[i] = mm::pcm(value);
            clips += value != out[i];
        }
    }
    void observe(unsigned k, const int32_t *local, const Block &b, const Block &c, const mm::Sample *out) {
        for (unsigned i = 0; i < Frames; ++i) {
            if (!attack[0] && local[i])
                attack[0] = k * Frames + i;
            if (!attack[1] && b[i])
                attack[1] = k * Frames + i;
            if (!attack[2] && c[i])
                attack[2] = k * Frames + i;
            if (k == Cut && !i)
                jump = std::abs(out[i] - previous);
            peak = std::max(peak, uint32_t(std::abs(int(out[i]))));
            previous = out[i];
            digest = hash(digest, out[i]);
        }
    }
};
struct Timing {
    unsigned total = 0, max = 0;
    void add(unsigned us) {
        total += us;
        max = std::max(max, us);
    }
};
struct Node {
    unsigned role = 0, width = 0;
    Mode mode = Split;
    Score score;
    Bank bank;
    Mix mix;
    Timing mixing, rendering, receiving;
    unsigned missing[3]{}, firstLoss = 0, lastBad[3]{};
    int32_t delay[Ring][Frames]{};
    Wire plans[Ring]{};
    Block out{};
    void init(unsigned board, Mode run, unsigned cap) {
        role = board;
        mode = run;
        width = cap;
        score.routes.width = cap;
    }
    void prime(unsigned k, Wire &tx) {
        if (!role) {
            score.controls(tx, k);
            plans[k % Ring] = tx;
        } else {
            tx = {};
            seal(tx, role, k, 0);
        }
    }
    void receive(unsigned k, unsigned board, const Wire &wire, Block &pcm) {
        if (valid(wire, board, k) && score.routes.live[board]) {
            wire.unpack(1, pcm);
        } else {
            ++missing[board];
            if (!firstLoss)
                firstLoss = k;
            // One bad return is a gap. Two consecutive failures remove that
            // worker for the rest of the take. Never mix a stale ring slot.
            if (lastBad[board] + 1 == k && missing[board] > 1 && score.routes.live[board])
                score.routes.retire(board);
            lastBad[board] = k;
        }
    }
    template <class Clock>
    void process(unsigned k, const Wire &first, const Wire &second, Wire &tx, Clock clock) {
        const unsigned target = k + Hop;
        const Wire &control = role == 0 ? plans[k % Ring] : role == 1 ? second : first;
        if (!role) {
            Block b{}, c{};
            if (mode != Solo) {
                unsigned start = clock();
                receive(k, 1, first, b);
                receive(k, 2, second, c);
                receiving.add(clock() - start);
            }
            unsigned start = clock();
            mix.sum(delay[k % Ring], b, c, out);
            mixing.add(clock() - start);
            mix.observe(k, delay[k % Ring], b, c, out);
            prime(target, tx);
        } else
            tx = {};
        int32_t *sum = delay[target % Ring];
        std::fill_n(sum, Frames, 0);
        if (!role || valid(control, 0, k)) {
            unsigned start = clock();
            if (!role || mode != Solo)
                bank.render(control, role, mode == Solo ? 3 : 1, width, sum);
            rendering.add(clock() - start);
        } else
            ++missing[0];
        if (role) {
            for (unsigned j = 0; j < Frames; ++j)
                tx.set(j, 1, uint16_t(sum[j]));
            seal(tx, role, target, control.get(3, 0));
            if (role == 2 && mode == Loss && target >= Cut)
                tx = {};
        }
    }
};
} // namespace spread
