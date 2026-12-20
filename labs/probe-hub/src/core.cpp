#include "core.hpp"
#include "pins.h"
#include <stdio.h>
#include <string.h>

namespace hub {
bool Line::feed(char c) {
    if (c == '\n') {
        if (n && text[n - 1] == '\r')
            --n;
        text[n] = 0;
        if (invalid)
            text[0] = 0;
        return true;
    }
    if (c == '\r' || (c >= 32 && c < 127)) {
        if (n && text[n - 1] == '\r')
            invalid = true;
        if (n < sizeof(text) - 1)
            text[n++] = c;
        else
            invalid = true;
    } else
        invalid = true;
    return false;
}

void Hub::log(Event e) { records[cursor++ % logSize] = {io.now(), e, (uint8_t)slot}; }
void Hub::invalidate() {
    ++epoch;
    stale += count;
    head = count = ready = 0;
    io.release();
    active = false;
    slot = 0;
}
void Hub::lost() {
    log(Event::loss);
    invalidate();
    action = Action::none;
#ifdef HUB_FOUR
    for (auto &a : attached)
        a = {};
#endif
    for (unsigned i = 1; i <= HUB_PORTS; i++)
        if (io.ports[i - 1].enabled)
            io.uart(i, false);
}

bool Hub::enqueue(const uint8_t *b, unsigned n, unsigned received_epoch) {
    if (received_epoch != epoch || action != Action::none) {
        ++stale;
        return false;
    }
    if (!n || n > 64 || count == depth) {
        ++rejects;
        return false;
    }
    Packet &p = queue[(head + count++) % depth];
    p = {epoch, (uint8_t)slot, (uint8_t)n, {}};
    memcpy(p.data, b, n);
    // A group of QueueCommands packets awaits an ExecuteCommands or other terminator.
    if (*b != 0x7e || !slot)
        ready = count;
    return true;
}
bool Hub::pop(Packet &p) {
    if (!ready)
        return false;
    p = queue[head++ % depth];
    --ready;
    --count;
    if (!current(p)) {
        ++stale;
        log(Event::stale);
        return false;
    }
    ++packets;
    return true;
}
static unsigned number(const char *line, const char *verb) {
    size_t n = strlen(verb);
    if (strncmp(line, verb, n) || line[n] != ' ' || line[n + 1] < '1' || line[n + 1] > '0' + HUB_PORTS ||
        line[n + 2])
        return 0;
    return line[n + 1] - '0';
}

#ifdef HUB_FOUR
// ATTACH records the commissioning owner's assertion. The five-wire cable
// cannot detect presence, power or identity by itself. Each command that
// enables a path must refer to the current attachment on that socket.
void Hub::detach(unsigned port) {
    if (slot == port)
        invalidate();
    if (io.ports[port - 1].enabled)
        io.uart(port, false);
    attached[port - 1] = {};
}
static bool tail(const char *line, const char *verb, unsigned &port, const char *&args) {
    size_t n = strlen(verb);
    if (strncmp(line, verb, n) || line[n] != ' ' || line[n + 1] < '1' ||
        line[n + 1] > '0' + HUB_PORTS || line[n + 2] != ' ')
        return false;
    port = line[n + 1] - '0';
    args = line + n + 3;
    return true;
}
#endif

void Hub::command(const char *line, char *out, size_t cap) {
    ++commands;
    auto error = [&](const char *code) {
        ++rejects;
        if (!strcmp(code, "BUSY"))
            log(Event::busy);
        snprintf(out, cap, "ERR %s", code);
    };
    if (action != Action::none)
        return error("RESTARTING");
#ifdef HUB_FOUR
    unsigned port;
    const char *args;
    char normalized[16];
    if (tail(line, "ATTACH", port, args)) {
        const bool swd = !strncmp(args, "SWD ", 4);
        if (!swd && strncmp(args, "UART ", 5))
            return error("ARG");
        const char *uid = args + (swd ? 4 : 5);
        if (strlen(uid) != 16 || strspn(uid, "0123456789ABCDEF") != 16 ||
            !strcmp(uid, "0000000000000000") || !strcmp(uid, "FFFFFFFFFFFFFFFF"))
            return error("UID");
        auto &target = attached[port - 1];
        if (target.generation || nextGeneration == UINT32_MAX)
            return error("BUSY");
        for (auto &other : attached)
            if (!strcmp(other.uid, uid))
                return error("DUPLICATE");
        strcpy(target.uid, uid);
        target.debug = swd;
        target.generation = ++nextGeneration;
        snprintf(out, cap, "OK ATTACH slot=%u uid=%s generation=%u mode=%s", port, uid,
                 target.generation, swd ? "SWD" : "UART");
        return;
    }
    if (unsigned s = number(line, "DETACH")) {
        detach(s);
        snprintf(out, cap, "OK DETACH slot=%u", s);
        return;
    }
    if (number(line, "RESET"))
        return error("FAMILY");
    const bool select = tail(line, "SELECT", port, args);
    if (number(line, "SELECT"))
        return error("STALE");
    if (select || (tail(line, "UART", port, args) && strcmp(args, "OFF"))) {
        auto &target = attached[port - 1];
        char expected[24];
        snprintf(expected, sizeof expected, "%s%u", select ? "" : "ON ", target.generation);
        if (!target.generation || strcmp(args, expected))
            return error("STALE");
        if (select && !target.debug)
            return error("UART_ONLY");
        snprintf(normalized, sizeof normalized, select ? "SELECT %u" : "UART %u ON", port);
        line = normalized;
    }
#endif
    if (!strcmp(line, "HELP")) {
#ifdef HUB_FOUR
        snprintf(out, cap,
                 "OK HELP INFO VERSION PINS STATUS ATTACH DETACH SELECT DESELECT RELEASE_FORCE "
                 "UART DIAG LOG SELFTEST REBOOT BOOTSEL");
#else
        snprintf(out, cap,
                 "OK HELP INFO VERSION PINS STATUS SELECT DESELECT RESET RELEASE_FORCE UART DIAG "
                 "LOG SELFTEST REBOOT BOOTSEL");
#endif
    } else if (!strcmp(line, "INFO")) {
        snprintf(out, cap,
                 "OK INFO serial=%s board=waveshare_rp2040_zero profile=%s proto=%u run=%u",
                 io.serial, HUB_PROFILE, HUB_PORTS == 4 ? 2u : 1u, RUN_MASK);
    } else if (!strcmp(line, "VERSION")) {
        snprintf(out, cap, "OK VERSION version=%s git=%s build=%s", HUB_VERSION, HUB_REV,
                 HUB_BUILD);
    } else if (unsigned s = number(line, "PINS")) {
        const auto p = pins[s - 1];
        snprintf(out, cap,
                 "OK PINS slot=%u swclk=%u swdio=%u tx=%u rx=%u run=%u run_enabled=%u uart=%s", s,
                 p.clk, p.dio, p.tx, p.rx, p.run, (RUN_MASK >> (s - 1)) & 1u,
                 p.uart == UART_PIO ? "pio" : (p.uart == 1 ? "uart1" : "uart0"));
    } else if (!strcmp(line, "STATUS")) {
        snprintf(out, cap, "OK STATUS slot=%u active=%u epoch=%u queued=%u pending=%u", slot,
                 active, epoch, count, io.pending());
    } else if (!strcmp(line, "DIAG")) {
        char extra[240]{};
        io.resources(extra, sizeof extra);
        snprintf(
            out, cap,
            "OK DIAG commands=%u rejects=%u packets=%u stale=%u forced=%u faults=%u events=%u %s",
            commands, rejects, packets, stale, forced, faults, cursor, extra);
    } else if (unsigned s = number(line, "DIAG")) {
        auto &p = io.ports[s - 1];
        snprintf(out, cap, "OK DIAG slot=%u enabled=%u baud=%u rx=%u tx=%u overflow=%u errors=%u",
                 s, p.enabled, p.baud, p.rx, p.tx, p.dropped, p.errors);
    } else if (!strncmp(line, "LOG", 3)) {
        unsigned back = 0;
        if (line[3]) {
            if (line[3] != ' ' || !line[4])
                return error("ARG");
            for (auto p = line + 4; *p; ++p) {
                if (*p < '0' || *p > '9' || back >= logSize)
                    return error("ARG");
                back = back * 10 + (*p - '0');
            }
        }
        if (back >= cursor || back >= logSize)
            return error("RANGE");
        const auto &r = records[(cursor - 1 - back) % logSize];
        static const char *names[] = {"start",      "mount", "loss",  "select", "release",
                                      "reset",      "busy",  "fault", "update", "connect",
                                      "disconnect", "stale", "uart"};
        snprintf(out, cap, "OK LOG ms=%u event=%s slot=%u", r.ms, names[(int)r.event], r.slot);
    } else if (!strcmp(line, "SELFTEST")) {
        unsigned mask = signal_mask();
        if (__builtin_popcount(mask) != SIGNAL_COUNT || (mask & (BIT_PIN(15) | BIT_PIN(16))) ||
            count > depth || ready > count || slot > HUB_PORTS || (active && !slot))
            return error("INVARIANT");
        snprintf(out, cap, "OK SELFTEST pins=%u queue=ok state=ok", unsigned(SIGNAL_COUNT));
    } else if (!strcmp(line, "RELEASE FORCE")) {
        ++forced;
        log(Event::release);
        invalidate();
        snprintf(out, cap, "OK RELEASE slot=0 epoch=%u", epoch);
    } else if (!strcmp(line, "BOOTSEL") || !strcmp(line, "REBOOT")) {
        if (busy() || slot)
            return error("BUSY");
        action = (*line == 'B') ? Action::bootsel : Action::reboot;
        log(Event::update);
        snprintf(out, cap, "OK %s serial=%s", line, io.serial);
#ifdef HUB_RESCUE
    } else
        return error("RESCUE");
#else
    } else if (unsigned s = number(line, "SELECT")) {
        if (busy())
            return error("BUSY");
        if (s != slot) {
            invalidate();
            slot = s;
            log(Event::select);
        }
        snprintf(out, cap, "OK SELECT slot=%u epoch=%u", slot, epoch);
    } else if (!strcmp(line, "DESELECT")) {
        if (busy())
            return error("BUSY");
        log(Event::release);
        invalidate();
        snprintf(out, cap, "OK DESELECT slot=0");
    } else if (unsigned s = number(line, "RESET")) {
        bool run = (RUN_MASK & (1u << (s - 1)));
        if (!run && (busy() || (slot && slot != s)))
            return error("BUSY");
        if (run && slot == s && busy())
            return error("BUSY");
        log(Event::reset);
        if (!io.reset(s, run)) {
            ++faults;
            return error("NO_TARGET");
        }
        snprintf(out, cap, "OK RESET slot=%u via=%s", s, run ? "RUN" : "SWD");
    } else if (!strncmp(line, "UART ", 5) && line[5] >= '1' && line[5] <= '0' + HUB_PORTS && line[6] == ' ') {
        unsigned s = line[5] - '0';
        bool on = !strcmp(line + 7, "ON");
        if (!on && strcmp(line + 7, "OFF"))
            return error("ARG");
        if (!io.uart(s, on))
            return error("LINE_CODING");
        log(Event::uart);
        snprintf(out, cap, "OK UART slot=%u enabled=%u", s, on);
    } else
        error("COMMAND");
#endif
}
} // namespace hub
