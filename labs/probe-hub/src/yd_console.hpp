#pragma once
#include <stdint.h>
#include <string.h>

namespace yd {
enum class Command { none, identity, help, reboot, bootsel, panel, apc };

inline bool panel_request(const char *s, unsigned n) {
    if (n == 5 && (!memcmp(s, "panel", n) || !memcmp(s, "clear", n) || !memcmp(s, "frame", n)))
        return true;
    if (n == 4 && !memcmp(s, "grid", n))
        return true;
    if (n == 6 && !memcmp(s, "led", 3)) {
        return (s[3] == 'R' || s[3] == 'G' || s[3] == 'B') &&
               s[4] >= '0' && s[4] <= '2' && s[5] >= '0' && s[5] <= '9' &&
               (s[4] != '2' || s[5] <= '3');
    }
    if (n < 4 || n > 7 || memcmp(s, "tag", 3))
        return false;
    for (unsigned i = 3; i < n; ++i)
        if (!(s[i] >= '0' && s[i] <= '9') && !(s[i] >= 'A' && s[i] <= 'Z'))
            return false;
    return true;
}

// Binary frames take precedence. Discard a malformed or overlong command
// through its terminator so a suffix can never turn into a reset.
class Console {
    char line[8]{};
    unsigned used = 0;

public:
    const char *request() const { return line; }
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
#ifdef HUB_WORKBENCH
        if ((n == 3 && !memcmp(line, "apc", n)) || (n == 7 && !memcmp(line, "devices", n)) ||
            (n == 6 && !memcmp(line, "padOff", n)) ||
            (n == 6 && !memcmp(line, "pad", 3) && (line[3] == 'R' || line[3] == 'B' || line[3] == 'G') &&
             line[4] >= '0' && line[4] <= '3' && line[5] >= '0' && line[5] <= '9')) {
            line[n] = 0;
            return Command::apc;
        }
#endif
#ifdef HUB_PANEL
        if (n < sizeof line && panel_request(line, n)) {
            line[n] = 0;
            return Command::panel;
        }
#endif
        return Command::none;
    }
};
} // namespace yd
