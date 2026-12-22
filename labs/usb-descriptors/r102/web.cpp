// Replay the measured traces through the same cable mapping and note owner as
// the boards. No USB I/O or board identifiers in this translation unit.
#include "phrase.hpp"
#include <algorithm>
#include <cstdio>
namespace {
using namespace duet;
struct Mark {
    unsigned sent, arrival, late, complete, service, dispatch, reply;
};
struct Take {
    unsigned refresh, pictures, irq, duration, peak;
    Mark event[beats * 8];
};
#include "timings.inc"
static_assert(std::size(timings) == 6);
struct Summary {
    unsigned complete[3 * beats * 8]{}, reply[3 * beats * 8]{};
    unsigned events{}, repaints{}, irq{}, duration{}, peak{};
    explicit Summary(bool busy) {
        for (auto &t : timings) {
            if (bool(t.refresh) != busy)
                continue;
            if (events + std::size(t.event) > std::size(complete))
                return;
            repaints += t.pictures;
            irq += t.irq;
            duration += t.duration;
            peak = std::max(peak,t.peak);
            for (auto &m : t.event) {
                complete[events] = m.complete;
                reply[events++] = m.reply;
            }
        }
        std::sort(complete, complete + events);
        std::sort(reply, reply + events);
    }
};
} // namespace
extern "C" const char *r102Trace(unsigned busy, unsigned run) {
    if (busy > 1 || run >= 3)
        return "{}";
    unsigned index = 0, which = 0;
    for (const auto &t : timings) {
        if (bool(t.refresh) == bool(busy) && which++ == run)
            break;
        ++index;
    }
    if (index >= std::size(timings))
        return "{}";
    const auto &t = timings[index];
    Summary data(busy);
    if (data.events != 3 * 8 * beats)
        return "{}";
    const auto rank = (data.events * 95 + 99) / 100 - 1;
    static char out[28000];
    int at = snprintf(out, sizeof out,
                      R"({"packets":%u,"lights":%u,"pictures":%u,"in95":%u,"rt95":%u,"rtMax":%u,"irq":%u,"window":%u,"peak":%u,"events":[)",
                      data.events, data.repaints * lamps, t.pictures, data.complete[rank], data.reply[rank],
                      data.reply[data.events - 1], data.irq, data.duration, data.peak);
    Keys owner;
    unsigned stamp = fnv;
    for (unsigned i = 0; i < beats * 8; ++i) {
        const auto &m = t.event[i];
        const auto &hit = bar[i % beats];
        auto p = hit.p;
        auto ret = response(i, p);
        owner.apply(p);
        stamp = hash(stamp, p);
        if (m.sent != i / beats * period + hit.us + m.late - t.event[0].late || m.complete > m.reply ||
            m.arrival >= period * 8 || at < 0 || unsigned(at) > sizeof out - 192)
            return "{}";
        at += snprintf(out + at, sizeof out - at, "%s[%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%u,%u]",
                       i ? "," : "", m.arrival, m.sent, m.complete, m.reply, m.service, m.dispatch, p[0] >> 4,
                       p[1], p[2], p[3], owner.held, owner.pedal, p[0] == 0x19 ? strength(p[2]) : 0, ret[2],
                       ret[3]);
    }
    if (owner.held || owner.pedal || owner.pad || stamp != 0xae615145)
        return "{}";
    snprintf(out + at, sizeof out - at, "]}");
    return out;
}
