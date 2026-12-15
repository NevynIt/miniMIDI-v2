#include "lab/gain.hpp"
#include <array>
#include <chrono>
#include <iostream>
int main() {
    std::array<std::int16_t, 128> input{}, output{};
    input.fill(1000);
    constexpr int repetitions = 20000;
    std::int64_t checksum = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < repetitions; ++i) {
        if (lab::apply_gain(input.data(), output.data(), input.size(), 128 + (i % 3)) != lab::Status::ok) return 1;
        checksum += output[0];
    }
    const auto elapsed = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
    std::cout << "Host-only benchmark; block=128; iterations=" << repetitions
              << "; mean_us=" << elapsed / repetitions << "; checksum=" << checksum << '\n';
}
