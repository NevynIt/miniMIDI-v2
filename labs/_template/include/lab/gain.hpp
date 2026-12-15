#pragma once
#include <cstddef>
#include <cstdint>

namespace lab {
inline constexpr std::size_t max_samples = 4096;
enum class Status : std::int32_t { ok = 0, invalid_gain = 1, invalid_buffer = 2, too_large = 3 };
// Gain is Q8: 256 = unity; allowed range 0..1024. Truncate toward zero,
// then saturate to int16. No writes on validation failure. Zero length is valid.
// Caller owns live buffers of count samples. Buffers must be disjoint or identical;
// partial overlap is unsupported. No allocation, I/O, shared state or clock access.
[[nodiscard]] Status apply_gain(const std::int16_t* input, std::int16_t* output,
                               std::size_t count, std::int32_t gain_q8) noexcept;
}
