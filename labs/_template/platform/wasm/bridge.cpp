#include "lab/gain.hpp"

extern "C" {
std::int32_t lab_abi_version() { return 1; }
std::int32_t lab_max_samples() { return static_cast<std::int32_t>(lab::max_samples); }
std::int32_t lab_apply_gain(const std::int16_t* input, std::int16_t* output,
                            std::int32_t count, std::int32_t gain) {
    if (count < 0) return static_cast<std::int32_t>(lab::Status::too_large);
    return static_cast<std::int32_t>(lab::apply_gain(input, output, static_cast<std::size_t>(count), gain));
}
}
