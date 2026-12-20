#pragma once
#include "scratch.hpp"
#include <algorithm>
#include <vector>

namespace tape {

struct Assumptions {
    Word depth; // pages per lane, also the writer queue bound
    Word writeUs;
    Word stallUs = 0, stallAt = Never;
    Word flipAt = Never, omitAt = Never;
    Word extraReadUs = 0;
};
struct Counters {
    Word reads = 0, writes = 0, writeHigh = 0, readHighUs = 0, writeHighUs = 0;
    Word mainMiss = 0, otherMiss = 0, lateCompletions = 0, writeDrops = 0;
    Word damaged = 0, stale = 0, forwarded = 0, prefillUs = 0, drainUs = 0;
    Word firstFault = Never, lastFault = Never, episodes = 0, longest = 0, run = 0;
    Word minAhead = Never;
    uint64_t busyUs = 0;
    void observe(Word tick, bool fault) {
        if (!fault) {
            run = 0;
            return;
        }
        firstFault = std::min(firstFault, tick);
        lastFault = tick;
        if (!run)
            ++episodes;
        longest = std::max(longest, ++run);
    }
};
// One virtual device. Reads and writes share the same service clock, including
// a transfer already running when the next audio window begins. No sleeping.
// The timing sweep runs this scheduler with PCM copies disabled. Full runs
// use the identical deadlines with pread/pwrite at virtual completion.
template <bool PCM> class Service {
    const Word length, count, width;
    const Head mode;
    const Assumptions cfg;
    const std::vector<Word> &trace;
    Scratch *scratch;
    std::vector<Request> requests;
    std::vector<Write> writes;
    Word first = 0, used = 0, now = 0;
    uint64_t clock = 0, finish = 0;
    bool active = false;
    Request *reading = nullptr;
    Word readingDue = 0;

    Request &at(Word tick, unsigned lane) { return requests[(tick % cfg.depth) * width + lane]; }
    void reserve(Word tick) {
        for (unsigned i = 0; i < width; ++i) {
            Request &r = at(tick, i);
            r.due = tick < count ? tick : Never;
            r.serial = wanted(mode, length, tick, i);
            r.ready = false;
            r.check = Check::OK;
        }
    }

    // Some reverse/fast reads cross the writer. An old prefetch would be
    // incorrect there. Wait for the correct turn, then use an unflushed page
    // directly if present. A queued write is immutable until completion.
    void forward() {
        if (!used || width == 1)
            return;
        for (auto &r : requests) {
            if (r.ready || r.due == Never || r.serial >= length + now ||
                r.serial < length + writes[first].tick)
                continue;
            for (Word i = 0; i < used; i++) {
                const auto &w = writes[(first + i) % cfg.depth];
                if (r.serial == length + w.tick) {
                    if constexpr (PCM)
                        r.page = w.page;
                    r.ready = true;
                    ++stats.forwarded;
                    break;
                }
            }
        }
    }

    bool issue() {
        Word due = used ? writes[first].tick + 1 + cfg.depth : Never;
        reading = nullptr;
        for (auto &r : requests) {
            if (r.ready || r.due == Never || r.serial >= length + now)
                continue;
            if (r.due < due || (r.due == due && !reading)) {
                reading = &r;
                due = r.due;
            }
        }
        if (!reading && !used)
            return false;
        Word cost;
        if (reading) {
            readingDue = reading->due;
            cost = trace[stats.reads % trace.size()] + cfg.extraReadUs;
            ++stats.reads;
            stats.readHighUs = std::max(stats.readHighUs, cost);
        } else {
            const Word index = writes[first].tick;
            cost = cfg.writeUs + (index == cfg.stallAt ? cfg.stallUs : 0);
            ++stats.writes;
            stats.writeHighUs = std::max(stats.writeHighUs, cost);
        }
        stats.busyUs += cost;
        finish = clock + cost;
        active = true;
        return true;
    }

    void complete() {
        clock = finish;
        active = false;
        if (reading) {
            // The queue slot may have been reassigned while a read stalled.
            if (reading->due != readingDue) {
                ++stats.lateCompletions;
                return;
            }
            if constexpr (PCM) {
                scratch->get(reading->serial % length, reading->page);
                reading->check = reading->page.check(length, reading->serial);
                stats.damaged += reading->check == Check::Damaged;
                stats.stale += reading->check == Check::Stale;
            }
            reading->ready = true;
        } else {
            auto &w = writes[first];
            if constexpr (PCM) {
                if (w.tick == cfg.flipAt)
                    w.page.audio.samples[17].l ^= 0x4000;
                if (w.tick != cfg.omitAt)
                    scratch->put(w.tick % length, w.page);
            }
            first = (first + 1) % cfg.depth;
            --used;
        }
    }
    void empty() {
        while (active || issue())
            complete();
    }
    bool publish(Word tick, const Audio &previous) {
        if (used == cfg.depth) {
            ++stats.writeDrops;
            return false;
        }
        Write &w = writes[(first + used++) % cfg.depth];
        stats.writeHigh = std::max(stats.writeHigh, used);
        w.tick = tick;
        if constexpr (PCM) {
            w.page.audio = previous;
            w.page.seal(length, tick + length);
        }
        return true;
    }

  public:
    Counters stats{};
    struct Snapshot {
        Word ahead, queued, missed, bad, stale;
        bool dropped;
    } last{};
    Service(Word size, Word ticks, Head head, Assumptions settings, const std::vector<Word> &times,
            Scratch *file)
        : length(size), count(ticks), width(lanes(head)), mode(head), cfg(settings), trace(times),
          scratch(file), requests(settings.depth * width), writes(settings.depth) {
        require(cfg.depth > 0 && cfg.depth < length && cfg.depth <= count && !trace.empty() && (!PCM || file),
                "bad schedule");
        for (Word i = 0; i < cfg.depth; i++)
            reserve(i);
        empty();
        stats.prefillUs = clock;
    }

    // At tick n only the preceding live page can be enqueued. The effect
    // owns the current input snapshot and constructs its replacement during
    // the next fifteen slots. The worker runs up to the following boundary.
    void window(Inputs &input, const Audio &previous) {
        bool ok = !now || publish(now - 1, previous);
        forward();
        last = {0, used, 0, 0, 0, !ok};
        while (last.ahead < cfg.depth && now + last.ahead < count) {
            const auto &r = at(now + last.ahead, 0);
            if (!r.ready || r.check != Check::OK)
                break;
            ++last.ahead;
        }
        if (now + cfg.depth <= count)
            stats.minAhead = std::min(stats.minAhead, last.ahead);
        for (unsigned i = 0; i < width; i++) {
            Request &r = at(now, i);
            require(r.due == now, "read queue lost alignment");
            if (r.ready && r.check == Check::OK) {
                if constexpr (PCM)
                    input.data[i] = r.page.audio;
            } else {
                if (!r.ready) {
                    ++(i ? stats.otherMiss : stats.mainMiss);
                    last.missed |= 1u << i;
                } else if (r.check == Check::Stale)
                    last.stale |= 1u << i;
                else
                    last.bad |= 1u << i;
                if constexpr (PCM)
                    input.data[i] = {};
                ok = false;
            }
        }
        stats.observe(now, !ok);
        reserve(now + cfg.depth);
        forward();
        const uint64_t end = clock + PeriodUs;
        while (active || issue()) {
            if (finish > end)
                break;
            complete();
        }
        clock = end;
        ++now;
    }
    void drain(const Audio &last) {
        require(now == count, "short take");
        if (!publish(count - 1, last))
            stats.observe(count, true);
        empty();
        stats.drainUs = clock - uint64_t(count) * PeriodUs - stats.prefillUs;
        require(stats.writes + stats.writeDrops == count && used == 0, "write accounting");
    }
};
} // namespace tape
