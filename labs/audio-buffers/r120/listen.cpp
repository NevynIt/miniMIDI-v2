// Web and native rehearsal of the same wire contract. The source is R97's
// digital render. No browser, board, USB or speaker is needed to score it.
#include "adapter.hpp"
#include "control.hpp"
#include "reverse.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace r120;
enum Stem { Mix, Dry, Harmony, Wet, Swell, Forward, Back, Stems };
enum Case { Together, Late, Drop, Restart };
constexpr unsigned Count = 2000, Samples = Count * Frames;
constexpr unsigned Return = 576000, Start = Return - Rate, Base = Start / Frames;
constexpr Plan plan{77, 1, 1, {11, 22, 33}};
int16_t phrase[Samples];
Stereo audio[Stems][Count];
unsigned invalid, missing, reversed;

int16_t sample(unsigned frame) {
    // Drop the single priming block. Leave half a second for the reverse.
    if (frame >= 24000 && frame < Rate)
        return 0;
    return phrase[Frames + frame % Rate];
}
Stereo client(Role source, uint32_t t) {
    Stereo s{};
    for (unsigned j = 0; j < Frames; ++j) {
        auto n = t * Frames + j;
        s.pcm[2 * j] = phrase[(n + (source == Role::A ? 0 : 48000)) % Samples];
        s.pcm[2 * j + 1] = phrase[(n + (source == Role::A ? 24000 : 72000)) % Samples];
    }
    return s;
}
Batch cues(Role r, unsigned t) {
    Batch events{};
    // Same pitch on different cables and sessions travels both ways.
    if (t % 500 == 0 || t % 500 == 375)
        events.append({uint8_t(r == Role::A ? 13 : 47), uint8_t(r), r == Role::A ? 101u : 303u, 3,
                       uint8_t(t % 500 ? 0x80 : 0x90), 62, uint8_t(t % 500 ? 0 : 93)});
    return events;
}
void alpha(uint32_t t, Wire &a) {
    a.begin(plan.peer(Role::A), Base + t);
    Stereo dry{}, send{};
    for (unsigned j = 0; j < Frames; ++j) {
        const auto v = sample(t * Frames + j);
        dry.pcm[2 * j] = dry.pcm[2 * j + 1] = v;
        send.pcm[2 * j] = v;
        send.pcm[2 * j + 1] = v / 2;
    }
    a.put(Main, dry);
    a.put(Send, send);
    a.put(Aux, dry);
    a.put(Bridge, client(Role::A, t));
    a.midi(Computer, cues(Role::A, t));
    Batch notes{};
    if (t % 250 == 0 && (t < 500 || t >= 1000)) {
        const uint8_t keys[] = {62, 65, 69, 72};
        notes.append({13, 1, 11, 3, 0x90, keys[(t / 250) % 4], uint8_t(t % 500 ? 66 : 92)});
    }
    a.midi(Notes, notes);
    a.seal();
}
struct Octave {
    uint32_t phase = 0, step = 0, age = 0;
    unsigned velocity = 0;
    void reset() { *this = {}; }
    bool process48(const Work &x, Stereo &s) {
        unsigned n = 0;
        for (unsigned j = 0; j < Frames; ++j) {
            while (n < x.notes.count && x.notes.events[n].offset == j) {
                auto e = x.notes.events[n++];
                phase = age = 0;
                velocity = e.b;
                step = e.a == 62   ? 52553399
                       : e.a == 65 ? 62497143
                       : e.a == 69 ? 78741067
                                   : 93639235;
            }
            if (!step || age >= 9600)
                continue;
            const int pos = int(phase >> 16);
            const int tri = (pos < 32768 ? pos : 65535 - pos) - 16384;
            const int env = age < 240 ? int(age) * 40 : 9600 - int(age);
            const int v = (tri * env / 9600) * int(velocity) / 512;
            s.pcm[2 * j] = int16_t(v);
            s.pcm[2 * j + 1] = int16_t(v * 2 / 3);
            ++age;
            phase += step;
        }
        return true;
    }
};
struct Echo {
    // 122 ms + the 3 ms transport hop = one sixteenth at 120 BPM.
    static constexpr unsigned Delay = 122;
    Stereo history[Delay]{};
    unsigned at = 0, fill = 0;
    void reset() { at = fill = 0; }
    bool process48(const Work &x, Stereo &s) {
        if (fill == Delay) {
            for (unsigned j = 0; j < 2 * Frames; ++j)
                s.pcm[j] = history[at].pcm[j ^ 1] / 2;
        } else
            ++fill;
        history[at] = x.send;
        at = (at + 1) % Delay;
        return true;
    }
};
struct Charlie {
    Echo echo;
    Reverse reverse;
    Peer tag = plan.peer(Role::C);
    void begin() {
        tag = plan.peer(Role::C);
        echo.reset();
        reverse.arm(Start, Return);
    }
    void prepare(unsigned mode, unsigned t, const Input *a, Wire &c) {
        const unsigned k = Base + t;
        if (mode == Restart && t == 875) {
            ++tag.boot;
            reverse.reset();
            echo.reset();
        }
        c.begin(tag, k);
        if (a) {
            const Work x = work(*a, k - Hop);
            bool lost = mode == Drop && t >= 1000 && t < 1375;
            if (!lost)
                process48(echo, x, c);
            else {
                Stereo discarded{};
                echo.process48(x, discarded);
            }
            reverse.capture(*a, k - Hop);
            reverse.emit(c);
        }
        c.put(Bridge, client(Role::C, t));
        c.midi(Computer, cues(Role::C, t));
        c.seal();
    }
};
Charlie charlie;
Wire b[Hop], c[Hop];
} // namespace

extern "C" int16_t *r120_phrase() { return phrase; }
extern "C" const int16_t *r120_stem(unsigned stem) {
    return stem < Stems ? audio[stem][0].pcm : nullptr;
}
extern "C" unsigned r120_count(unsigned metric) {
    return metric == 0 ? invalid : metric == 1 ? missing : reversed;
}
extern "C" void r120_listen(unsigned mode, unsigned matrix) {
    using namespace r120;
    invalid = missing = reversed = 0;
    charlie.begin();
    Octave voice;
    Peer approved = plan.peer(Role::C);
    for (unsigned t = 0; t < Hop; ++t) {
        b[t].begin(plan.peer(Role::B), Base + t);
        b[t].seal();
        charlie.prepare(mode, t, nullptr, c[t]);
    }
    for (unsigned t = 0; t < Count; ++t) {
        const uint32_t k = Base + t;
        Wire a;
        alpha(t, a);
        const Input ia(&a, plan.peer(Role::A), k);
        Wire &nextB = b[t % Hop], &nextC = c[t % Hop];
        if (mode == Restart && t == 1125)
            ++approved.boot; // explicit controller rebind
        const Input ib(&nextB, plan.peer(Role::B), k);
        const Input ic(mode == Late && t == 1125 ? nullptr : &nextC, approved, k);
        invalid += !ic.ok();
        ia.read(Main, audio[Dry][t]);
        ib.read(Main, audio[Harmony][t]);
        const bool wet = ic.read(Main, audio[Wet][t]);
        missing += t >= Hop && !wet;
        reversed += ic.read(Aux, audio[Swell][t]);
        Batch events;
        bridge(Role::C, ia, Matrix(matrix), audio[Forward][t], events);
        bridge(Role::A, ic, Matrix(matrix), audio[Back][t], events);
        for (unsigned i = 0; i < Frames * 2; ++i) {
            const int v = audio[Dry][t].pcm[i] + audio[Harmony][t].pcm[i] + audio[Wet][t].pcm[i] +
                          audio[Swell][t].pcm[i];
            audio[Mix][t].pcm[i] = int16_t(v);
        }
        // Release the two worker snapshots only after all reads.
        nextB.begin(plan.peer(Role::B), k + Hop);
        process48(voice, work(ia, k), nextB);
        nextB.seal();
        charlie.prepare(mode, t + Hop, &ia, nextC);
    }
}

#ifndef __EMSCRIPTEN__
uint32_t hash(Stem stem, unsigned ch) {
    uint32_t value = 0;
    for (const auto &s : audio[stem])
        for (unsigned j = 0; j < Frames; ++j)
            value = (value ^ uint32_t(s.pcm[2 * j + ch])) * 16777619u;
    return value;
}
int main() {
    assert(std::fread(phrase, sizeof(int16_t), Samples, stdin) == Samples &&
           std::getc(stdin) == EOF);
    assert(*phrase == 0 && phrase[48] != 0);
    uint32_t dry = 0, bravo = 0, forward = 0, reverse = 0;
    for (unsigned mode = 0; mode < 4; ++mode) {
        r120_listen(mode, 0);
        auto silent = [](const Stereo &s) {
            for (auto v : s.pcm)
                if (v)
                    return false;
            return true;
        };
        if (mode == Together) {
            dry = hash(Dry, 0);
            bravo = hash(Harmony, 0);
            forward = hash(Forward, 1);
            reverse = hash(Swell, 0);
        }
        assert(dry == hash(Dry, 0) && bravo == hash(Harmony, 0) && forward == hash(Forward, 1));
        assert(mode == Restart || reverse == hash(Swell, 0));
        assert(invalid == (mode == Restart ? 250u : mode == Late ? 1u : 0u));
        assert(missing == (mode == Drop ? 375u : invalid) &&
               reversed == (mode == Restart ? 125u : 250u));
        assert(!silent(audio[Harmony][3]) && silent(audio[Harmony][2]));
        for (unsigned t = 0; t < Count; ++t) {
            const bool rejected =
                (mode == Late && t == 1125) || (mode == Restart && t >= 875 && t < 1125);
            const bool wetOff = rejected || (mode == Drop && t >= 1000 && t < 1375);
            assert(silent(audio[Back][t]) == rejected);
            for (unsigned j = 0; j < Frames; ++j) {
                const auto n = t * Frames + j;
                const int rev = (n >= 36000 && n < 48000 && !(mode == Restart && n >= 42000))
                                    ? phrase[48 + 47999 - n]
                                    : 0;
                int v = 0;
                if (t >= 125 && !wetOff)
                    v = sample(n - 6000);
                assert(audio[Wet][t].pcm[2 * j] == v / 2 / 2 &&
                       audio[Wet][t].pcm[2 * j + 1] == v / 2);
                for (unsigned channel = 0; channel < 2; ++channel) {
                    auto i = 2 * j + channel;
                    assert(audio[Swell][t].pcm[i] == rev);
                    assert(audio[Dry][t].pcm[i] == sample(n));
                    assert(audio[Mix][t].pcm[i] ==
                           sample(n) + audio[Harmony][t].pcm[i] + rev + audio[Wet][t].pcm[i]);
                }
            }
        }
        std::printf("%u %u %u %u", mode, invalid, missing, reversed);
        for (auto stem : {Mix, Dry, Harmony, Wet, Swell, Forward, Back})
            std::printf(" %08x/%08x", hash(stem, 0), hash(stem, 1));
        std::puts("");
    }
}
#endif
