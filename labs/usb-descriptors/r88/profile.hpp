#pragma once
#include <cstdint>
#include <cstring>

namespace r88 {
enum class Mode { Studio, Solo };
enum class Action { Pass, Info, Unavailable, Stay, Solo, Studio, Restart, Rom };
struct Command {
    Action action;
    const char* reply;
};

// A volatile request is valid on exactly one intentional watchdog reboot.
// The normal timeout path, cold power and torn records all restore Studio.
struct Ticket {
    uint32_t first, second;
};
constexpr Ticket request{0x534f4c38u, ~0x534f4c38u};
constexpr Mode choose(Ticket t, bool deliberate) {
    return deliberate && t.first == request.first && t.second == request.second ? Mode::Solo : Mode::Studio;
}

inline Command parse(const char* s, Mode now, bool both) {
    if (!strcmp(s, "BOOTSEL") || !strcmp(s, "!R80 BOOTSEL"))
        return {Action::Rom, "R88 BOOTSEL"};
    if (!strcmp(s, "REBOOT") || !strcmp(s, "!R80 REBOOT"))
        return {Action::Restart, "R88 REBOOT"};
    if (!strcmp(s, "profile"))
        return {Action::Info, now == Mode::Solo ? "R88 solo" : "R88 studio"};
    if (!strcmp(s, "profile solo") || !strcmp(s, "profile studio")) {
        bool solo = !strcmp(s, "profile solo");
        if ((now == Mode::Solo) == solo)
            return {Action::Stay, "OK"};
        if (!both)
            return {Action::Unavailable, "ERR"};
        return {solo ? Action::Solo : Action::Studio, "OK"};
    }
    if (!strncmp(s, "profile ", 8))
        return {Action::Unavailable, "ERR"};
    return {Action::Pass, nullptr};
}

// R43 session boundary. Invalid input poisons a whole line, including a
// possible BOOTSEL suffix. Neither prefixes nor pending replies survive DTR.
template <unsigned N> struct Line {
    char text[N]{};
    unsigned used{};
    bool bad{};
    void clear() {
        used = 0;
        bad = false;
    }
    template <class Receive> void feed(int c, Receive receive) {
        if (c == '\n' || c == '\r') {
            if (used || bad) {
                text[used] = 0;
                receive(bad ? "" : text);
                clear();
            }
        } else if (c >= 32 && c < 127 && used < N - 1)
            text[used++] = char(c);
        else
            bad = true;
    }
};
} // namespace r88
