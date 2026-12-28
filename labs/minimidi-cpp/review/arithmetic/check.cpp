#include "mix.hpp"
#include <cstdio>

static Sample sample(int raw) {
#ifdef Q15
    return Sample(raw);
#else
    return raw / 32768.f;
#endif
}

// Print exact multiples of 2^-30 for these shared, Q15-grid inputs.
static long long units(Sample x) {
#ifdef Q15
    return 32768LL * x;
#else
    return static_cast<long long>(x * 1073741824.f);
#endif
}

static void test(int a, int b, int c, int d, int g, int h, int j, int k) {
    Input in{};
    const int signal[] = {a, b, c, d};
    const int gain[] = {g, h, j, k};
    for (int v = 0; v < 4; ++v) {
        in.gain[v] = sample(gain[v]);
        for (auto& x : in.voice[v].data) x = sample(signal[v]);
    }
    Block out{};
    MIX(&in, &out);
    for (auto x : out.data)
        if (x != out.data[0]) __builtin_trap();
    std::printf("%lld\n", units(out.data[0]));
}

int main() {
    test(1,0,0,0, 16384,0,0,0);
    test(-1,0,0,0, 16384,0,0,0);
    test(1,1,1,1, 8192,8192,8192,8192);
    test(-32768,-32768,-32768,-32768, -32768,-32768,-32768,-32768);
    test(24576,24576,24576,24576, -32768,-32768,-32768,-32768);
    test(-24576,-24576,24576,0, -32768,-32768,-32768,0);
    test(-24576,24576,-24576,0, -32768,-32768,-32768,0);
    test(32767,1,-32767,0, 32767,1,32767,0);
    test(32767,1,-32767,0, 32767,16383,32767,0);
}
