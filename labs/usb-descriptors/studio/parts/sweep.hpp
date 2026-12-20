#pragma once
#include <cstdint>
// R05 sweep-1, dsp-vm b7aeb688baa3 r05/control.hpp and bindings.json.
// Studio samples the ordered points. Feedback is quantized to Q7.
namespace sweep {
constexpr int low = -10000, high = 10000, colour0 = 400, colour1 = 4400, feedback0 = 7200, feedback1 = 1200,
              pan0 = -10000, pan1 = 10000;
struct Values {
    int16_t colour, feedback, pan;
    bool operator==(const Values&) const = default;
};

// Nearest integer, signed ties away from zero. Products fit 32 bits for these domains.
constexpr int nearest(int n, int d) {
    return (n + (n < 0 ? -d / 2 : d / 2)) / d;
}
constexpr int16_t map(int x, int lo, int hi, int a, int b) {
    return nearest(a * (hi - x) + b * (x - lo), hi - lo);
}
constexpr Values fan(int x) {
    return {map(x, low, high, colour0, colour1), map(x, low, high, feedback0, feedback1),
            map(x, low, high, pan0, pan1)};
}
} // namespace sweep
