#pragma once
#include "image.hpp"
#include <cstdio>

namespace r80 {
constexpr unsigned usbPort = 1, uartPort = 2, idleMs = 15000;
enum class Restart { none, normal, bootsel };

// Both links are stop-and-wait. A malformed line stays discarded to its delimiter.
struct Line {
    char text[2 * sector + 48];
    unsigned used{};
    bool bad{};
    uint32_t last{};
    void clear() {
        used = 0;
        bad = false;
    }
    bool push(int c, uint32_t now) {
        if (used && uint32_t(now - last) > 2000)
            bad = true;
        last = now;
        if (c == '\r' || c == '\n') {
            if (!used && !bad)
                return false;
            text[used] = 0;
            return true;
        }
        if (c < 32 || c > 126 || used == sizeof(text) - 1)
            bad = true;
        else if (!bad)
            text[used++] = char(c);
        return false;
    }
};
inline int digit(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}
inline bool unhex(const char* s, Byte* out, unsigned n) {
    if (strlen(s) != n * 2)
        return false;
    for (unsigned i = 0; i < n; ++i) {
        int hi = digit(*s++), lo = digit(*s++);
        if (hi < 0 || lo < 0)
            return false;
        out[i] = Byte(hi * 16 + lo);
    }
    return true;
}
inline void hex(char* dest, const Byte* src, unsigned n) {
    constexpr char alphabet[] = "0123456789abcdef";
    while (n--) {
        *dest++ = alphabet[*src >> 4];
        *dest++ = alphabet[*src++ & 15];
    }
    *dest = 0;
}
inline bool number(const char* s, unsigned& n) {
    if (!s || !*s)
        return false;
    n = 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9' || n > capacity / 10)
            return false;
        n = 10 * n + (*s - '0');
    }
    return n <= capacity;
}
inline char* word(char*& s) {
    char* start = s;
    if (s && (s = strchr(s, ' ')))
        *s++ = 0;
    return start;
}
template <class Flash> struct Receiver {
    Banks<Flash> banks;
    unsigned active;
    const char* uid;
    unsigned owner{}, received{};
    uint32_t last{};
    bool verified{};
    Restart restart{};
    Record next{};
    alignas(4) Byte payload[sector]{};
    char reply[256]{};
    void drop(unsigned port) {
        if (owner == port)
            owner = 0;
    }
    void expire(uint32_t now) {
        if (owner && uint32_t(now - last) >= idleMs)
            owner = 0;
    }
    // nullptr lets the ordinary Studio CDC, Lua and project commands through.
    const char* dispatch(unsigned port, Line& line, uint32_t now) {
        if (line.bad)
            return "R80 ERR frame\n";
        char* s = line.text;
        if (!strncmp(s, "!R80 ", 5))
            return receive(port, s + 5, now);
        if (!strcmp(s, "BOOTSEL") || !strcmp(s, "REBOOT"))
            return receive(port, s, now);
        if (owner && port == usbPort)
            return "R80 ERR busy\n";
        return nullptr;
    }
    const char* receive(unsigned port, char* s, uint32_t now) {
        expire(now);
        const auto current = banks.read(active);
        const unsigned target = active ^ 1;
        char hash[65];
        if (!strcmp(s, "INFO")) {
            hex(hash, current.hash, 32);
            snprintf(
                reply, sizeof reply,
                "R80 INFO board=WeAct-RP2350B uid=%s slot=%c gen=%u len=%u sha=%s confirmed=%u busy=%u\n",
                uid, 'A' + active, unsigned(current.generation), unsigned(current.length), hash,
                unsigned(banks.confirmed(active)), owner);
            return reply;
        }
        if (owner && owner != port)
            return "R80 ERR busy\n";
        if (!strcmp(s, "ABORT")) {
            drop(port);
            return "R80 ABORTED\n";
        }
        if (!strcmp(s, "BOOTSEL") || !strcmp(s, "REBOOT")) {
            bool rom = s[0] == 'B';
            restart = rom ? Restart::bootsel : Restart::normal;
            return rom ? "R80 BOOTSEL\n" : "R80 REBOOT\n";
        }
        if (!current.valid(active) || !banks.confirmed(active))
            return "R80 ERR unconfirmed\n";
        char* verb = word(s);
        if (!strcmp(verb, "BEGIN")) {
            if (owner)
                return "R80 ERR busy\n";
            auto slot = word(s);
            auto length = word(s);
            auto sha = word(s);
            unsigned n;
            if (!s || strcmp(s, uid) || slot[0] != char('A' + target) || slot[1] || !number(length, n) ||
                !n || n % sector || current.generation == UINT32_MAX)
                return "R80 ERR target\n";
            next = {magic, target, current.generation + 1, n, {}, 0};
            if (!unhex(sha, next.hash, 32))
                return "R80 ERR hash\n";
            next.check = crc(&next, 48);
            owner = port;
            received = 0;
            verified = false;
            last = now;
            return target ? "R80 READY B\n" : "R80 READY A\n";
        }
        if (!owner)
            return "R80 ERR idle\n";
        if (!strcmp(verb, "DATA")) {
            auto offset = word(s);
            auto sum = word(s);
            unsigned pos;
            Byte be[4];
            if (!s || !number(offset, pos) || pos != received || received >= next.length)
                return "R80 ERR offset\n";
            if (!unhex(sum, be, 4) || !unhex(s, payload, sector) ||
                (uint32_t(be[0]) << 24 | uint32_t(be[1]) << 16 | uint32_t(be[2]) << 8 | be[3]) !=
                    crc(payload, sector))
                return "R80 ERR crc\n";
            if (!pos) {
                if (!imageStart(payload, target, next.length))
                    return "R80 ERR board\n";
                if (!banks.flash.write(meta(target), nullptr, 0, true))
                    return "R80 ERR journal\n";
            }
            if (!banks.flash.write(base(target) + pos, payload, sector, true))
                return "R80 ERR flash\n";
            received += sector;
            last = now;
            snprintf(reply, sizeof reply, "R80 ACK %u\n", received);
            return reply;
        }
        if (!strcmp(verb, "VERIFY") && !s) {
            verified = received == next.length && banks.matches(next);
            if (!verified)
                return "R80 ERR digest\n";
            last = now;
            hex(hash, next.hash, 32);
            snprintf(reply, sizeof reply, "R80 VERIFIED %s\n", hash);
            return reply;
        }
        if (!strcmp(verb, "ACTIVATE") && !s) {
            if (!verified || !banks.matches(next))
                return "R80 ERR verify\n";
            if (!banks.publish(next))
                return "R80 ERR publish\n";
            restart = Restart::normal;
            return target ? "R80 ACTIVATE B\n" : "R80 ACTIVATE A\n";
        }
        return "R80 ERR command\n";
    }
};
} // namespace r80
