#include "lab/gain.hpp"
#include <cstdint>
int main() {
    const std::int16_t input[2] = {-1000, 1000};
    std::int16_t output[2]{};
    const auto status = lab::apply_gain(input, output, 2, 128);
    return status == lab::Status::ok && output[0] == -500 && output[1] == 500 ? 0 : 1;
}
