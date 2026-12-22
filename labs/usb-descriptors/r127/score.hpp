#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

// The two panel clients share a score, never a clock or a stream.
// Local files are compared only after both clients have exited.
namespace score {
using namespace std;
struct Msg {
    int ms;
    uint8_t s, a, b;
};
constexpr int Cut = 2250;
inline const char* names[] = {"straight", "swap", "left", "right", "mix", "onset"};
inline int mode(const string& name) {
    for (int j = 0; j < 6; j++)
        if (name == names[j])
            return j;
    throw runtime_error("unknown matrix");
}

struct Take {
    char role;
    unsigned run;
    string matrix, sources, ending;
    int duration() const { return ending == "long" ? 40000 : 8000; }
    // Leave room to keep ALSA primed through the last R120 block.
    unsigned capacity() const { return (duration() + 250) * 48; }
    bool audio() const { return sources != "midi"; }
    bool muted() const { return sources == "midi" || (sources != "both" && sources[0] != role); }
    bool cut() const { return role == 'C' && ending == "cut"; }
    Take(char who, unsigned n, const string& m, const string& s, const string& e)
        : role(who), run(n), matrix(m), sources(s), ending(e) {
        mode(matrix);
        if (!run || run > 1000000000 || (role != 'A' && role != 'C') ||
            (sources != "A" && sources != "C" && sources != "both" && sources != "midi") ||
            (ending != "cut" && ending != "full" && ending != "long") || (ending == "cut" && audio()) ||
            (ending == "long" && !audio()))
            throw runtime_error("invalid take");
    }
};

struct Trace {
    struct Stamp {
        int64_t us;
        char kind;
        unsigned at, n, data;
    };
    Take take;
    vector<int16_t> tx, rx;
    vector<Stamp> log;
    vector<Msg> notes;
    unsigned played = 0, captured = 0, index = 0, seed;
    string stats;
    void record(int64_t us, char kind, unsigned at, unsigned n, unsigned data = 0) {
        log.push_back({us, kind, at, n, data});
    }
    void midi(int64_t us, char kind, uint8_t s, uint8_t a, uint8_t b) { record(us, kind, s, a, b); }
    explicit Trace(Take t, unsigned nonce)
        : take(t), tx(t.capacity() * 2), rx(t.capacity() * 2), seed(nonce) {
        log.reserve(t.duration() * 4);
        const bool alpha = t.role == 'A';
        // Same MIDI channel, D4 and pedal at the same time. Different releases.
        // C can go away while held. A continues for a further four seconds.
        uint8_t v = alpha ? 51 : 101;
        notes = {{550, 144, 62, v},
                 {820, 128, 62, v},
                 {1050, 144, uint8_t(alpha ? 65 : 67), v},
                 {1320, 128, uint8_t(alpha ? 65 : 67), v},
                 {1750, 144, 62, v},
                 {1890, 176, 64, 127},
                 {alpha ? 2760 : 2480, 128, 62, v},
                 {alpha ? 3020 : 2720, 176, 64, 0}};
        int melody[] = {62, 65, 69, 72, 69, 65, 62, 60};
        for (int j = 0; j < 8; j++) {
            int ms = 3250 + j * 375 + (alpha ? 0 : 125);
            uint8_t pitch = uint8_t(melody[j] + (alpha ? 0 : 7));
            notes.push_back({ms, 144, pitch, uint8_t(v + j)});
            notes.push_back({ms + 180, 128, pitch, uint8_t(v + j)});
        }
        if (t.ending == "long") {
            for (int repeat = 1; repeat < 5; repeat++) {
                for (int j = 0; j < 24; j++) {
                    auto m = notes[j];
                    m.ms += 8000 * repeat;
                    notes.push_back(m);
                }
            }
        }
        if (t.matrix == "onset") {
            if (t.sources != "both")
                throw runtime_error("onset needs both desks");
            notes.clear();
        }
        if (take.muted())
            return;
        // A 125-ms pulse. A nonce changes every lane's polarity pattern.
        // Distinct L/R codes survive arithmetic folding. Low-level triangle
        // notes decay between probes. The head and tail are exact zero.
        unsigned rnd = seed | 1;
        for (unsigned j = 0; j < unsigned((t.duration() - 2000) / 125); j++) {
            unsigned frame = 48 * (750 + j * 125 + (alpha ? 0 : 37));
            record(0, 'P', frame, j);
            for (int k = 0; k < 32; k++) {
                rnd = 1664525u * rnd + 1013904223u;
                tx[(frame + k) * 2] = int16_t((rnd >> 31 ? 1 : -1) * (alpha ? 4096 : 3072));
                tx[(frame + k) * 2 + 1] = int16_t((rnd & (1u << 30) ? 1 : -1) * (alpha ? 1024 : 1536));
            }
            if (t.matrix == "onset") {
                const int ms = int(frame / 48);
                notes.push_back({ms, 144, 62, uint8_t(v + j % 13)});
                notes.push_back({ms + 55, 128, 62, v});
                for (unsigned k = 0; k < 32; ++k)
                    tx[(frame + k) * 2 + 1] = 0;
                continue;
            }
            if (j % 3)
                continue;
            const unsigned steps[] = {401, 458, 534, 601, 534, 458, 401, 357};
            for (unsigned ch = 0; ch < 2; ch++) {
                unsigned phase = 0;
                for (int k = 0; k < 4096; k++) {
                    const int tri = abs(int(phase & 65535) - 32768) - 16384;
                    tx[(frame + 48 + k) * 2 + ch] = int16_t(tri * (4096 - k) / 32768);
                    phase += steps[(j / 3 + (alpha ? 0 : 2)) % 8] * (1 + ch);
                }
            }
        }
    }
    template <class Send> void due(int64_t now, Send send) {
        while (index < notes.size() && now >= notes[index].ms * 1000LL) {
            auto m = notes[index++];
            const auto sent = send(m);
            midi(sent, 'M', m.s, m.a, m.b);
        }
    }
    void save(const string& prefix, const string& kind) const {
        ofstream f(prefix + ".log");
        f.exceptions(ios::badbit | ios::failbit);
        f << kind << ' ' << take.role << ' ' << take.run << ' ' << take.matrix << ' ' << take.sources << ' '
          << take.ending << ' ' << seed << ' ' << played << ' ' << captured << '\n';
        for (const auto& s : log)
            f << s.us << ' ' << s.kind << ' ' << s.at << ' ' << s.n << ' ' << s.data << '\n';
        f.close();
        auto put = [&](const char* name, const void* ptr, size_t bytes) {
            ofstream file(prefix + name, ios::binary);
            file.exceptions(ios::badbit | ios::failbit);
            file.write(static_cast<const char*>(ptr), bytes);
            file.close();
        };
        put(".out", tx.data(), 4 * played);
        put(".in", rx.data(), 4 * captured);
        put(".stats", stats.data(), stats.size());
    }
};
} // namespace score
