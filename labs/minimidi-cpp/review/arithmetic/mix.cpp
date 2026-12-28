#include "mix.hpp"

#ifdef Q15
using Sum = long long;
static_assert(sizeof(Sum) >= 8);
static Sum product(Sample x, Sample gain) {
    return Sum(x) * gain;
}
static Sample store(Sum x) {
    // Four products fit even after the half-unit rounding adjustment.
    const Sum n = (x + (x < 0 ? -16384 : 16384)) / 32768;
    return n < -32768 ? -32768 : n > 32767 ? 32767 : Sample(n);
}
[[maybe_unused]] static Sum restore(Sample x) {
    return Sum(x) * 32768;
}
#else
using Sum = float;
static Sum product(Sample x, Sample gain) {
    return x * gain;
}
static Sample store(Sum x) {
    return x < -1.f ? -1.f : x > 1.f ? 1.f : x;
}
[[maybe_unused]] static Sum restore(Sample x) {
    return x;
}
#endif

extern "C" void MIX(const Input* input, Block* output) {
    for (int i = 0; i < 32; ++i) {
#ifdef EACH
        Sample saved = 0;
#else
        Sum sum = 0;
#endif
        for (int v = 0; v < 4; ++v) {
            const Sum term = product(input->voice[v].data[i], input->gain[v]);
#ifdef EACH
            saved = store(restore(saved) + term);
#else
            sum += term;
#endif
        }
#ifdef EACH
        output->data[i] = saved;
#else
        output->data[i] = store(sum);
#endif
    }
}
