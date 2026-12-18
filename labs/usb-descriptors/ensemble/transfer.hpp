#pragma once
#include <cstdint>
#include <cstring>
#include "command.hpp"

namespace band {
// Single writer on core 0. DVM's own checksum covers the entire image.
// Each chunk also carries a byte offset so stale or missing chunks fail closed.
struct Transfer {
    unsigned size = 0, expected = 0, slot = 0;
    uint8_t bytes[2048]{};
    bool begin(unsigned target, unsigned length) {
        size = expected = slot = 0;
#ifdef MM_STUDIO
        if (target < 1 || target > 5 || !length || length > (target == 5 ? 1536 : sizeof bytes))
#else
        if (target < 1 || target > 3 || length < 12 || length > sizeof bytes)
#endif
            return false;
        slot = target;
        expected = length;
        return true;
    }
    bool append(const char* line) {
        if (!slot)
            return false;
        unsigned offset = 0;
        if (*line < '0' || *line > '9')
            return false;
        while (*line >= '0' && *line <= '9') {
            offset = offset * 10 + unsigned(*line++ - '0');
            if (offset > sizeof bytes)
                return false;
        }
        if (*line++ != ' ' || offset != size)
            return false;
        auto n = strlen(line);
        if (!n || n % 2 || size + n / 2 > expected)
            return false;
        auto hex = [](char c) {
            return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
        };
        for (unsigned i = 0; i < n; i += 2) {
            unsigned a = hex(line[i]), b = hex(line[i + 1]);
            if (a > 15 || b > 15)
                return false;
            bytes[offset++] = uint8_t(a * 16 + b);
        }
        size = offset;
        return true;
    }
};
} // namespace band
