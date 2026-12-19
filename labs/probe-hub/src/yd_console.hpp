#pragma once
#include <stdint.h>
#include <string.h>

namespace yd {
enum class Command { none, identity, help, reboot, bootsel };

// Binary frames take precedence. Discard a malformed or overlong command
// through its terminator so a suffix can never turn into a reset.
class Console {
    char line[8]{};
    unsigned used = 0;

public:
    Command push(uint8_t ch) {
        if (ch == 0xa5) {
            used = 0;
            return Command::none;
        }
        if (ch == '?') {
            used = 0;
            return Command::identity; // Original one-byte probe role query.
        }
        if (ch != '\r' && ch != '\n') {
            if (used < sizeof line)
                line[used++] = char(ch);
            return Command::none;
        }
        const unsigned n = used;
        used = 0;
        if (n == 2 && !memcmp(line, "id", n))
            return Command::identity;
        if (n == 4 && !memcmp(line, "help", n))
            return Command::help;
        if ((n == 6 && !memcmp(line, "reboot", n)) || (n == 7 && !memcmp(line, "restart", n)))
            return Command::reboot;
        if (n == 7 && !memcmp(line, "bootsel", n))
            return Command::bootsel;
        return Command::none;
    }
};
} // namespace yd
