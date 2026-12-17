#pragma once
#include <cstring>

namespace mm {
// Strict decimal arguments. Avoid bringing the full libc scanner into a USB callback.
inline bool match(const char* line, const char* verb, unsigned* values, unsigned count) {
    auto length = std::strlen(verb);
    if (std::strncmp(line, verb, length) != 0)
        return false;
    line += length;
    for (unsigned i = 0; i < count; ++i) {
        if (*line != ' ')
            return false;
        ++line;
        if (*line < '0' || *line > '9')
            return false;
        unsigned value = 0;
        while (*line >= '0' && *line <= '9') {
            value = value * 10 + unsigned(*line - '0');
            if (value > 20000)
                return false;
            ++line;
        }
        values[i] = value;
    }
    return *line == 0;
}
} // namespace mm
