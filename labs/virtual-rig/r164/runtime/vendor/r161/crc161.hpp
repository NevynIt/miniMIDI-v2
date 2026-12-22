// From miniMIDI DSP-VM sampler/crc.hpp, isolated namespace for mixed builds.
#pragma once
#include <cstdint>
#include <cstddef>
namespace mm161 {
inline uint32_t update(uint32_t state, const uint8_t *src, size_t len) {
    struct Table {
        uint32_t words[256]{};
        constexpr Table() {
            for (unsigned i = 0; i < 256; ++i) {
                unsigned v = i;
                for (int j = 0; j < 8; ++j)
                    v = (v >> 1) ^ ((v & 1) ? 0xedb88320u : 0);
                words[i] = v;
            }
        }
    };
    static constexpr Table t;
    while (len--)
        state = t.words[(state ^ *src++) & 255] ^ (state >> 8);
    return state;
}
} // namespace mm161
