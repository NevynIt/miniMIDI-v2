#include "lab/gain.hpp"
#include <algorithm>

namespace lab {
Status apply_gain(const std::int16_t* input, std::int16_t* output,
                  std::size_t count, std::int32_t gain_q8) noexcept {
    if (gain_q8 < 0 || gain_q8 > 1024) return Status::invalid_gain;
    if (count > max_samples) return Status::too_large;
    if (count != 0 && (input == nullptr || output == nullptr)) return Status::invalid_buffer;
    for (std::size_t i = 0; i < count; ++i) {
        const auto scaled = (static_cast<std::int32_t>(input[i]) * gain_q8) / 256;
        output[i] = static_cast<std::int16_t>(std::clamp(scaled, -32768, 32767));
    }
    return Status::ok;
}
}
