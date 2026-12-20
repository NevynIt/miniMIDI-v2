#pragma once
#include "pico/sha256.h"
#include "loader.hpp"

// The ARM trial contains no guest modules. Deliver the simulated card image from
// the host after boot. Accept one immutable image pinned when the host was built.
namespace medium {
constexpr uint8_t pins[][32] = {
#include "pins.inc"
};
static_assert(sizeof pins == 32 * r17::files);
inline unsigned received = 0;
inline bool ready() { return received == sizeof r17::card; }
inline int digit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
inline const char *append(const char *s) {
    if (ready() || std::strlen(s) != 32)
        return "R17 locked\n";
    unsigned page = received / r17::Page;
    auto *at = r17::card[page] + received % r17::Page;
    for (unsigned i = 0; i < 16; ++i) {
        int a = digit(*s++), b = digit(*s++);
        if (a < 0 || b < 0)
            return "R17 invalid\n";
        at[i] = uint8_t(a * 16 + b);
    }
    received += 16;
    if (received % r17::Page)
        return "+\n";
    pico_sha256_state_t state{};
    sha256_result_t result{};
    if (pico_sha256_try_start(&state, SHA256_BIG_ENDIAN, false) == PICO_OK) {
        pico_sha256_update_blocking(&state, r17::card[page], r17::Page);
        pico_sha256_finish(&state, &result);
        if (!std::memcmp(pins[page], result.bytes, 32))
            return "R17 page\n";
    }
    received -= r17::Page;
    return "R17 denied\n";
}
} // namespace medium
