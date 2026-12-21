#include <initializer_list>
#include "cue.hpp"
#include <cassert>
#include <cstdlib>
#include <cstdio>
int main() {
    float wave[2400];
    cue::table(wave);
    for (auto m : {cue::zero, cue::phrase, cue::floor, cue::reference}) {
        int peak = 0;
        for (unsigned i = 0; i < cue::frames; i++) {
            int v = abs(int32_t(cue::sample(m, i, wave)) >> 8);
            if (i <= 4800 || i >= 26399 || m == cue::floor || m == cue::zero)
                assert(!v);
            if (m == cue::reference && (i <= 11520 || i >= 18719))
                assert(!v);
            if (m == cue::phrase && (i % 7200 == 4800 || i % 7200 == 4799))
                assert(!v);
            assert(v <= 5293);
            if (v > peak)
                peak = v;
        }
        assert(peak == ((m == cue::phrase || m == cue::reference) ? 5293 : 0));
        printf("mode %d peak %d\n", int(m), peak);
    }
}
