// Simulated target witnesses and byte clocks. The router, DAP validation,
// command parser, foreground byte transfers and IRQ ring logic are production
// code.
#include "core.hpp"
#include "pins.h"
#include "probe.h"
#include "serial_flow.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

static_assert(HUB_PORTS == 4 && RUN_MASK == 0);
unsigned dap_execute(hub::Hub &, hub::Packet &, uint8_t *);

namespace {
struct Identity {
    unsigned family;
    const char *uid;
    bool debug;
};
// Synthetic role labels, never registry IDs. YDs differ only at the last digit.
constexpr Identity labels[] = {{2350, "A700000000000001", true},
                               {2040, "B700000000000002", true},
                               {2040, "B700000000000003", true},
                               {2040, "D700000000000004", false}};
struct Permit {
    unsigned probeSession, port, generation;
    Identity expected;
};
struct Stream {
    hub::SerialFlow flow;
    // Independent byte oracle for accepted RX bytes, including overrun tests.
    uint8_t want[hub::SerialFlow::depth]{};
    unsigned produced = 0, delivered = 0, checked = 0, sent = 0, mismatches = 0;
    unsigned skipped = 0, peak = 0;
    void discard(hub::Port &stats) {
        flow.discard(stats);
        skipped += produced - delivered;
        delivered = produced = sent = checked = 0;
    }
    static uint8_t pattern(unsigned i, unsigned seq) {
        return uint8_t((seq * 113u) ^ (seq >> 8) ^ (i * 43u));
    }
    void poll(hub::Port &stats, unsigned i, unsigned quota, bool blocked) {
        flow.poll(
            stats,
            [&](uint8_t *p, unsigned space) {
                unsigned n = quota < space ? quota : space;
                for (unsigned j = 0; j < n; ++j)
                    p[j] = ~pattern(i, sent++);
                return n;
            },
            [&]() { return blocked ? 0u : 128u; },
            [&](const uint8_t *p, unsigned n) {
                for (unsigned j = 0; j < n; ++j) {
                    if (delivered >= produced || p[j] != want[delivered % sizeof want])
                        ++mismatches;
                    ++delivered;
                }
                return n;
            });
    }
    void tick(hub::Port &stats, unsigned i, unsigned bytes) {
        unsigned incoming = bytes, outgoing = bytes;
        flow.pump(
            stats,
            [&](uint8_t &v) {
                if (!incoming)
                    return false;
                --incoming;
                v = pattern(i, stats.rx);
                if (produced - delivered < sizeof want) {
                    want[produced % sizeof want] = v;
                    ++produced;
                }
                return true;
            },
            [&]() { return outgoing > 0; },
            [&](uint8_t v) {
                if (v != uint8_t(~pattern(i, checked++)))
                    ++mismatches;
                --outgoing;
            });
        if (flow.rx.size() > peak)
            peak = flow.rx.size();
    }
};

struct Fixture : hub::Device {
    unsigned ms = 0, route = 0, session = 1, writes[4]{}, connects[4]{};
    unsigned plug[4] = {0, 1, 2, 3};
    bool power[4] = {true, true, true, true};
    bool waiting = false;
    Stream streams[4];
    void release() override { route = 0; }
    bool pending() const override { return waiting; }
    bool reset(unsigned, bool) override {
        assert(false);
        return false;
    }
    bool uart(unsigned n, bool enable) override {
        if (!enable)
            streams[n - 1].discard(ports[n - 1]);
        ports[n - 1].enabled = enable;
        return true;
    }
    unsigned now() const override { return ms; }
    void resources(char *p, size_t n) const override { snprintf(p, n, "mode=model"); }
    // Per-ms host service, 75 us IRQ cadence. Fractional bit times are
    // retained across calls. No assumption of exact USB scheduling on silicon.
    void advance(unsigned blocked = 0) {
        auto bytes = [](uint64_t t) { return unsigned((t * 11520u) / 1000000u); };
        const uint64_t start = uint64_t(ms) * 1000 / 75 * 75;
        const uint64_t end = uint64_t(++ms) * 1000 / 75 * 75;
        for (unsigned i = 0; i < 4; ++i)
            if (ports[i].enabled)
                streams[i].poll(ports[i], i, bytes(end) - bytes(start), blocked == i + 1);
        for (uint64_t t = start; t < end; t += 75)
            for (unsigned i = 0; i < 4; ++i)
                if (ports[i].enabled)
                    streams[i].tick(ports[i], i, bytes(t + 75) - bytes(t));
    }
    void drain() {
        for (unsigned k = 0; k < 16; ++k)
            for (unsigned i = 0; i < 4; ++i)
                if (ports[i].enabled)
                    streams[i].poll(ports[i], i, 0, false);
    }
} board;

hub::Hub h(board);
Permit tickets[4]{}, retired{};
char reply[448];
unsigned refused = 0;
template <class... Args> bool issue(const char *fmt, Args... args) {
    char cmd[96]{};
    int len;
    if constexpr (sizeof...(args) == 0)
        len = snprintf(cmd, sizeof cmd, "%s", fmt);
    else
        len = snprintf(cmd, sizeof cmd, fmt, args...);
    assert(len >= 0 && unsigned(len) < sizeof cmd);
    h.command(cmd, reply, sizeof reply);
    return !strncmp(reply, "OK ", 3);
}
bool matches(const Identity &a, const Identity &b) {
    return a.family == b.family && a.debug == b.debug && !strcmp(a.uid, b.uid);
}
// The host compares a recorded label with an independent, simulated
// observation. No discovery traffic, family-specific memory access or power
// sensing is implied.
bool commission(unsigned n, Identity expected) {
    unsigned i = n - 1;
    auto seen = labels[board.plug[i]];
    if (!board.power[i] || !matches(seen, expected))
        return false;
    if (!issue("ATTACH %u %s %s", n, seen.debug ? "SWD" : "UART", seen.uid))
        return false;
    tickets[i] = {board.session, n, h.attached[i].generation, seen};
    return issue("UART %u ON %u", n, tickets[i].generation);
}
void unplug(unsigned n) {
    retired = tickets[n - 1];
    bool ok = issue("DETACH %u", n);
    assert(ok);
    tickets[n - 1] = {};
}
void swap(unsigned a, unsigned b) {
    unplug(b);
    unplug(a);
    unsigned old = board.plug[a - 1];
    board.plug[a - 1] = board.plug[b - 1];
    board.plug[b - 1] = old;
    for (auto n : {a, b}) {
        bool ok = commission(n, labels[board.plug[n - 1]]);
        assert(ok);
    }
}
bool permit(const Permit &p) {
    if (!p.port || p.port > 4)
        return false;
    const unsigned i = p.port - 1;
    const auto &a = h.attached[i];
    return p.probeSession == board.session && p.generation && p.generation == a.generation &&
           a.debug && board.power[i] && matches(p.expected, labels[board.plug[i]]) &&
           !strcmp(a.uid, p.expected.uid);
}
unsigned packet(const uint8_t *data, unsigned len, uint8_t *out) {
    hub::Packet p;
    if (!h.enqueue(data, len, h.epoch) || !h.pop(p))
        return 0;
    return dap_execute(h, p, out);
}
bool selectPort(const Permit &p) {
    if (!permit(p)) {
        ++refused;
        return false;
    }
    if (!issue("SELECT %u %u", p.port, p.generation))
        return false;
    uint8_t out[64]{};
    const uint8_t connect[] = {2, 1};
    return packet(connect, sizeof connect, out) == 2 && out[1] == 1 && h.active;
}
constexpr uint8_t queued[] = {0x7e, 1, 5, 0, 1, 1, 0x55, 0xaa, 0x55, 0xaa};
constexpr uint8_t transfer[] = {5, 0, 1, 1, 0x55, 0xaa, 0x55, 0xaa};
bool request(const Permit &p, bool defer) {
    if (!permit(p) || p.port != h.slot || !h.active) {
        ++refused;
        return false;
    }
    if (defer)
        return h.enqueue(queued, sizeof queued, h.epoch);
    if (h.count)
        return false;
    uint8_t out[64]{};
    return packet(transfer, sizeof transfer, out) == 3 && out[2] == 1;
}
bool finish() {
    if (!h.count || !h.slot || !permit(tickets[h.slot - 1]))
        return false;
    const uint8_t end[] = {0x7f, 1, 1, 0, 0};
    if (!h.enqueue(end, sizeof end, h.epoch))
        return false;
    hub::Packet p;
    uint8_t out[64]{};
    while (h.pop(p))
        if (dap_execute(h, p, out) < 2 || out[1] != 1)
            return false;
    return !h.count;
}
} // namespace

// Only the physical end of the validated DAP route is substituted.
void swd_setup() {}
void swd_start(unsigned n) { board.route = n; }
void swd_release() { board.release(); }
bool swd_reset(unsigned, bool) {
    assert(false);
    return false;
}
unsigned swd_command(const uint8_t *req, uint8_t *out) {
    assert(board.route && board.route == h.slot);
    unsigned i = board.route - 1;
    assert(permit(tickets[i]));
    out[0] = req[0];
    out[1] = 0;
    if (req[0] == 2) {
        ++board.connects[i];
        out[1] = 1;
    } else if (req[0] == 5) {
        assert(h.active && req[2] == 1 && req[3] == 1);
        ++board.writes[board.plug[i]];
        out[1] = out[2] = 1;
        return 3;
    } else if (req[0] == 3)
        board.release();
    else
        assert(req[0] == 1);
    return 2;
}

extern "C" unsigned readout(unsigned n, unsigned key) {
    if (!n) {
        const unsigned vals[] = {h.slot,  h.active, h.count,      h.epoch,     h.stale,
                                 refused, board.ms, retired.port, board.route, h.rejects};
        return key < sizeof vals / sizeof *vals ? vals[key] : 0;
    }
    if (n > 4)
        return 0;
    unsigned i = n - 1;
    auto &s = board.ports[i];
    auto &stream = board.streams[i];
    const unsigned vals[] = {board.plug[i],
                             tickets[i].generation,
                             s.enabled,
                             s.tx,
                             s.rx,
                             s.dropped,
                             stream.mismatches,
                             board.writes[board.plug[i]],
                             pins[i].tx,
                             pins[i].rx,
                             pins[i].clk,
                             pins[i].dio,
                             stream.peak,
                             board.connects[i]};
    return key < sizeof vals / sizeof *vals ? vals[key] : 0;
}
extern "C" const char *uid(unsigned n) { return n && n <= 4 ? labels[board.plug[n - 1]].uid : ""; }
// Small action vocabulary shared by native checks and the read-only browser.
extern "C" const char *act(unsigned op, unsigned n, unsigned arg) {
    if (op == 0) {
        for (unsigned j = 1; j <= 4; ++j)
            if (!tickets[j - 1].generation && !commission(j, labels[board.plug[j - 1]]))
                return "Attachment refused";
        return "Four labelled fixtures attached. UARTs on, SWD idle.";
    }
    if (op == 1 && arg <= 60000) {
        for (unsigned j = 0; j < arg; ++j)
            board.advance();
        return "Serial clocks advanced.";
    }
    if (op == 2)
        return issue("DESELECT") ? "Debugger released. UARTs unchanged."
                                 : "Busy. Finish or discard the session first.";
    if (op == 3) {
        issue("RELEASE FORCE");
        return "Debugger released. Queued work discarded.";
    }
    if (op == 4) {
        h.lost();
        ++board.session;
        for (auto &t : tickets)
            t = {};
        return "Owner lost. All UARTs off, debugger released.";
    }
    if (op == 5) {
        if (!retired.port)
            return "Swap two targets first.";
        return request(retired, false) ? "ERROR. Unexpected write."
                                       : "Old request refused. No write sent.";
    }
    if (!n || n > 4 || !tickets[n - 1].generation)
        return "Attach the fixtures first.";
    const auto &p = tickets[n - 1];
    if (op == 6) {
        if (!p.expected.debug)
            return "UART only. SWD remains released on this socket.";
        return selectPort(p) ? "One debugger connected."
                             : "Busy. Release the current debugger first.";
    }
    if (op == 7 && arg && arg <= 4 && arg != n) {
        swap(n, arg);
        return "Replaced both attachments. Old requests are invalid.";
    }
    if (op == 8)
        return request(p, true) ? "Simulated write queued."
                                : "Queue refused. Check the selection and space.";
    if (op == 9)
        return finish() ? "Queued writes checked and applied in memory."
                        : "No executable group. Discard if full.";
    if (op == 10) {
        const uint8_t end[] = {3};
        uint8_t out[64]{};
        if (h.count || h.slot != n || packet(end, 1, out) != 2)
            return "Finish or discard pending work first.";
        return issue("DESELECT") ? "Debugger disconnected and deselected." : "Busy.";
    }
    if (op == 11 && (arg == 100 || arg == 250)) {
        const auto before = board.ports[n - 1].dropped;
        for (unsigned j = 0; j < arg; ++j)
            board.advance(n);
        for (unsigned j = 0; j < 20; ++j)
            board.advance();
        snprintf(reply, sizeof reply, "P%u reader paused for %u ms. %u bytes lost. Reader resumed.",
                 n, arg, board.ports[n - 1].dropped - before);
        return reply;
    }
    return "Invalid action.";
}
