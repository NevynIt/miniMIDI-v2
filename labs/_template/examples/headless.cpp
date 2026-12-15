#include "lab/gain.hpp"
#include <array>
#include <iostream>
int main() {
    const std::array<std::int16_t, 4> input{-1000, 0, 1000, 20000};
    std::array<std::int16_t, 4> output{};
    if (lab::apply_gain(input.data(), output.data(), input.size(), 512) != lab::Status::ok) return 1;
    for (auto sample : output) std::cout << sample << ' ';
    std::cout << '\n';
}
