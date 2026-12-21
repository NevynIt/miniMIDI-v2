// Bounds and lifetime checks around the unmodified CMSIS-DAP command engine.
// This file also runs in native tests with an instrumented pin driver.
#include "core.hpp"
#include "probe.h"
#include <cstring>

using namespace hub;
void dap_init() { swd_setup(); }
void dap_release() { swd_release(); }
bool dap_reset(unsigned slot, bool run) { return swd_reset(slot, run); }

namespace {
enum Command {
    Info = 0,
    HostStatus,
    Connect,
    Disconnect,
    Configure,
    Transfer,
    Block,
    Abort,
    WriteAbort,
    Delay,
    Reset,
    Pins = 0x10,
    Clock,
    Sequence,
    SwdConfig,
    SwdSequence = 0x1d,
    Queue = 0x7e,
    Execute = 0x7f
};
struct Span {
    unsigned bytes, reply;
};
unsigned le16(const uint8_t *b) { return b[0] + 256u * b[1]; }
// Worst-case response size, including successful posted AP reads and timestamps.
Span measure(const uint8_t *b, unsigned len) {
    if (!len)
        return {};
    switch (b[0]) {
    case Info:
        return {2, 8};
    case HostStatus:
        return {3, 2};
    case Connect:
    case SwdConfig:
        return {2, 2};
    case Disconnect:
    case Abort:
        return {1, 2};
    case Reset:
        return {1, 3};
    case Configure:
    case WriteAbort:
        return {6, 2};
    case Delay:
        if (len >= 3 && le16(b + 1) <= 1000)
            return {3, 2};
        break;
    case Pins:
        if (len >= 7 && !b[5] && !b[6] && le16(b + 3) <= 10000)
            return {7, 2};
        break;
    case Clock: {
        if (len < 5)
            break;
        unsigned hz = le16(b + 1) + (le16(b + 3) << 16);
        if (hz >= 10000 && hz <= 24000000)
            return {5, 2};
        break;
    }
    case Sequence:
        if (len >= 2)
            return {2u + ((b[1] ? unsigned(b[1]) : 256u) + 7) / 8, 2};
        break;
    case SwdSequence: {
        if (len < 2 || !b[1])
            break;
        Span s{2, 2};
        for (unsigned i = 0; i < b[1]; i++) {
            if (s.bytes >= len)
                return {};
            unsigned flags = b[s.bytes++], bits = flags & 63, n = bits ? (bits + 7) / 8 : 8;
            if (flags & 128)
                s.reply += n;
            else
                s.bytes += n;
        }
        return s;
    }
    case Transfer: {
        if (len < 3)
            break;
        Span s{3, 3};
        for (unsigned i = 0; i < b[2]; i++) {
            if (s.bytes >= len)
                return {};
            unsigned req = b[s.bytes++];
            if (!(req & 2) || (req & 16))
                s.bytes += 4;
            if (req & 2)
                s.reply += 4;
            if (req & 128)
                s.reply += 4;
        }
        return s;
    }
    case Block: {
        if (len < 5)
            break;
        unsigned n = le16(b + 2);
        return (b[4] & 2) ? Span{5, 4 + 4 * n} : Span{5 + 4 * n, 4};
    }
    }
    return {};
}

unsigned reject(Hub &h, uint8_t id, uint8_t *out) {
    ++h.rejects;
    out[0] = id;
    out[1] = 0xff;
    if (id == Connect)
        out[1] = 0;
    if (id == Block || id == Transfer) {
        out[1] = out[2] = 0;
        out[id == Block ? 3 : 2] = 8;
        return id == Block ? 4 : 3;
    }
    if (id == Queue || id == Execute) {
        out[0] = Execute;
        out[1] = 0;
    }
    return 2;
}
} // namespace
unsigned dap_execute(Hub &h, Packet &p, uint8_t *out) {
    if (!h.current(p) || !p.len || p.len > 64) {
        ++h.stale;
        return 0;
    }
    const auto *b = p.data;
    const auto id = *b;
    bool compound = id == Execute || id == Queue;
    if (compound && p.len < 2)
        return reject(h, id, out);
    unsigned n = compound ? b[1] : 1;
    unsigned input = compound ? 2 : 0, output = input;
    if (!n || n > 31)
        return reject(h, id, out);
    Span spans[31];
    // Validate the entire packet before allowing the first side effect.
    for (unsigned i = 0; i < n; ++i) {
        if (input >= p.len)
            return reject(h, id, out);
        unsigned op = b[input];
        if (compound && (op == Connect || op == Disconnect))
            return reject(h, id, out);
#ifdef HUB_FOUR
        if (op == Reset)
            return reject(h, id, out);
#endif
        bool harmless = op == Info || op == HostStatus || op == Disconnect;
        bool config = op == Clock || op == Configure || op == SwdConfig;
        if (!harmless && (!p.slot || (op == Connect ? h.active : (!config && !h.active))))
            return reject(h, id, out);
        auto s = spans[i] = measure(b + input, p.len - input);
        input += s.bytes;
        output += s.reply;
        if (!s.bytes || input > p.len || output > 64)
            return reject(h, id, out);
    }
    swd_start(p.slot);
    unsigned used = 0;
    if (compound) {
        out[0] = Execute;
        out[1] = n;
        used = 2;
        b += 2;
    }
    for (unsigned i = 0; i < n; i++) {
        if (!h.current(p)) {
            ++h.stale;
            return 0;
        }
        uint8_t tmp[72]{};
        unsigned got;
        if (*b == Abort) {
            tmp[0] = Abort;
            got = 2;
        } else
            got = swd_command(b, tmp);
        if (!got || got > spans[i].reply) {
            ++h.faults;
            h.log(Event::fault);
            // Drop this session's deferred work too. Keep the route reserved
            // until the host can read the failure and explicitly release it.
            h.stale += h.count;
            h.head = h.count = h.ready = 0;
            swd_release();
            h.active = false;
            return reject(h, id, out);
        }
        if (*b == Connect && tmp[1] == 1) {
            h.active = true;
            h.log(Event::connect);
        }
        if (*b == Disconnect) {
            h.active = false;
            h.log(Event::disconnect);
        }
        memcpy(out + used, tmp, got);
        used += got;
        b += spans[i].bytes;
    }
    return used;
}
