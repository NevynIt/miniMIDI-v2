#pragma once
#include "permit.hpp"
#include <cstring>

// Two transmitters play the X and Y roles from the archived A/B witness.
// Physical clock ownership never follows the selectable pattern source.
namespace rot {
using namespace trial;
constexpr unsigned ClockHz = 120000000, CaptureWords = 6400, Bytes = CaptureWords * 4, SamplesPerWord = 5;
static_assert(Len == 12 && First == 32766 && ClockHz / Rate * Len < CaptureWords * SamplesPerWord);
struct Profile {
    const char *name;
    Take take;
    int gap = -1;
    char pattern = '1';
};
inline constexpr Profile profiles[] = {{"missed", Missed},
                                       {"aligned", Normal},
                                       {"exact", PerFrame},
                                       {"interval", Interval},
                                       {"lost", Lost},
                                       {"novote", NoB},
                                       {"invalid", Invalid},
                                       {"missing", Missing},
                                       {"repeat", Repeat},
                                       {"starve", Starve},
                                       {"high", High},
                                       {"low", Low},
                                       {"g0", Normal, 0},
                                       {"g8", Normal, 8},
                                       {"g16", Normal, 16},
                                       {"g32", Normal, 32},
                                       {"invert", Normal, 32, '0'},
                                       {"toggle", Normal, 32, 't'}};
struct Setup {
    unsigned watch = 3, x = 3, y = 3, session = 0;
    Profile test{};
    bool parse(const char *s) {
        // 71 + observer + first writer + two decimal session digits + case
        if (strlen(s) < 7 || strncmp(s, "71", 2) != 0)
            return false;
        watch = s[2] - 'A';
        x = s[3] - 'A';
        if (watch > 2 || x > 2 || x == watch || s[4] < '0' || s[4] > '9' || s[5] < '0' || s[5] > '9')
            return false;
        y = 3 - watch - x;
        session = (s[4] - '0') * 10 + (s[5] - '0');
        if (!session)
            return false;
        for (auto p : profiles)
            if (!strcmp(s + 6, p.name)) {
                test = p;
                return true;
            }
        return false;
    }
    bool numbered(unsigned b) const { return b == y && test.gap < 0 && test.take != Missed; }
    bool skip(unsigned b) const {
        return b == y && (test.take == Missed || test.take == PerFrame || test.take == Interval);
    }
    bool stalled() const { return test.take == High || test.take == Low; }
    unsigned count(unsigned b) const {
        if (b == watch)
            return 0;
        if (!numbered(b))
            return Len * 16;
        return test.take == Starve ? Short : Len * 15;
    }
    // No training transmission from the observer. Fixture decisions are
    // injected at the same queue boundary as R67's measured control flight.
    void prepare(unsigned b, Flight &f) const {
        f = {};
        if (b == watch)
            return;
        if (test.gap >= 0) {
            for (unsigned i = 0; i < Len; ++i)
                for (unsigned j = 0; j < 256; ++j) {
                    unsigned k = j % 128;
                    if ((j < 128 ? x : y) != b || k >= 128u - test.gap)
                        continue;
                    // The first and last 8 bits in each active block are sentinels.
                    bool hi = test.pattern == '1' ||
                              (test.pattern == 't' && (k < 8 || k >= 120u - test.gap || ((j + i) & 1)));
                    f.pulses[i * 16 + j / 16] |= (hi ? 3u : 1u) << (30 - 2 * (j % 16));
                }
            return;
        }
        if (test.take == Missed && b == y) {
            for (unsigned i = 0; i < Len; ++i)
                for (unsigned w : {2u, 4u})
                    if (owner(First + i, w) == B) {
                        auto v = payload(i, w);
                        f.pulses[16 * i + 2 * w] = encode(v >> 16, true);
                        f.pulses[16 * i + 2 * w + 1] = encode(v, true);
                    }
            return;
        }
        Grant grant{session,   Start,
                    Start + 1, test.take == NoB ? 5u : 7u,
                    Vote,      unsigned(test.take != Lost && test.take != NoB)};
        f.prepare(b == x ? A : B, test.take, grant);
    }
};
inline uint32_t checksum(const uint8_t *p, unsigned len) {
    uint32_t state = 2166136261u;
    for (unsigned i = 0; i < len; ++i)
        state = lane37::mix(state, p[i]);
    return state;
}
} // namespace rot
