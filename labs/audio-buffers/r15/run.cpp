#include "render.hpp"

namespace tape {
struct Report {
    FILE *f;
    explicit Report(const char *path) : f(std::fopen(path, "wx")) { require(f, "new report"); }
    operator FILE *() const { return f; }
    ~Report() { std::fclose(f); }
    void flush() const { require(!std::ferror(f) && std::fflush(f) == 0, "writing report"); }
};
inline int64_t present(Word n) { return n == Never ? -1 : int64_t(n); }

const Trace &source(const char *name) {
    for (const auto &t : traces)
        if (!std::strcmp(t.name, name))
            return t;
    throw std::runtime_error("unknown trace");
}

struct Suite {
    Report takes{"takes.csv"}, seams{"seams.csv"}, probes{"probes.csv"}, timings{"timing.csv"},
        sweeps{"sweep.csv"}, events{"events.csv"};
    Suite() {
        std::fputs("case,bank,head,echo,tape_frames,rendered_frames,payload_bytes,bank_bytes,"
                   "out_crc32,wrong_main_frames,wrong_moving_frames,wrong_record_frames,wrong_out_frames,"
                   "first_bad_frame,peak_error,final_bad_pages,overlaps,writer_wraps,moving_wraps,"
                   "max_jump,max_excess_jump,saturated_frames\n",
                   takes);
        std::fputs("case,frame,writer_wrap,moving_wrap,jump_l,jump_r,expected_l,expected_r,max_error\n",
                   seams);
        std::fputs("case,frame,position,feedback_10000,live_l,live_r,old_l,old_r,moving_l,moving_r,"
                   "record_l,record_r,monitor_l,monitor_r\n",
                   probes);
        std::fputs("case,window,position,main_ready,writes_pending,miss_mask,bad_crc_mask,stale_mask,"
                   "write_drop,different_frames\n",
                   events);
        for (auto *file : {timings.f, sweeps.f})
            std::fputs("case,trace,head,pages,windows,depth,read_extra_us,write_us,stall_us,stall_write,"
                       "read_ops,write_ops,max_read_us,max_write_us,prefill_us,drain_us,busy_us,"
                       "write_high_pages,min_main_ready,forwarded,miss_main,miss_moving,expired,dropped,"
                       "bad_crc,stale,first_fault_window,last_fault_window,episodes,longest_windows\n",
                       file);
    }
    void timing(FILE *out, const char *id, const Trace &t, Head h, Word size, Word ticks,
                const Assumptions &a, const Counters &c) {
        row(out, id, t.name, label(h), size, ticks, a.depth, a.extraReadUs, a.writeUs, a.stallUs,
            present(a.stallAt), c.reads, c.writes, c.readHighUs, c.writeHighUs, c.prefillUs, c.drainUs,
            c.busyUs, c.writeHigh, c.minAhead, c.forwarded, c.mainMiss, c.otherMiss, c.lateCompletions,
            c.writeDrops, c.damaged, c.stale, present(c.firstFault), present(c.lastFault), c.episodes,
            c.longest);
    }

    Counters schedule(FILE *out, const char *id, const Trace &t, Head h, Word length, Word ticks,
                      Assumptions a) {
        Service<false> service(length, ticks, h, a, t.us, nullptr);
        Inputs in{};
        Audio previous{};
        for (Word i = 0; i < ticks; ++i) {
            if (!(i % 512))
                checkpoint();
            service.window(in, previous);
        }
        service.drain(previous);
        if (out)
            timing(out, id, t, h, length, ticks, a, service.stats);
        return service.stats;
    }

    Word take(const char *id, Word length, Word ticks, Head head, bool echo, const char *bank, Word capacity,
              const char *trace = nullptr, Assumptions a = {8, 2000}) {
        checkpoint();
        require(length && length <= Loop && ticks >= length && ticks <= 4 * Loop, "duration limit");
        Reference oracle(length);
        bool fault = false;
        if (trace) {
            const Trace &t = source(trace);
            Scratch file(length);
            Page page{};
            for (Word i = 0; i < length; ++i) {
                if (!(i % 128))
                    checkpoint();
                page.seal(length, i);
                file.put(i, page);
            }
            Service<true> service(length, ticks, head, a, t.us, &file);
            render(id, length, ticks, head, echo, service, oracle, seams, probes, events);
            file.verifySize();
            for (Word i = 0; i < length; ++i) {
                if (!(i % 128))
                    checkpoint();
                file.get(i, page);
                const Word expected = ticks + (i + length - ticks % length) % length;
                oracle.verify(i, page.audio, page.check(length, expected) == Check::OK);
            }
            auto &c = service.stats;
            timing(timings, id, t, head, length, ticks, a, c);
            // Replaying the same deadlines with no data must reproduce the
            // queue behaviour even if content corruption altered the signal.
            auto replay = schedule(nullptr, id, t, head, length, ticks, a);
            require(c.busyUs == replay.busyUs && c.mainMiss == replay.mainMiss &&
                        c.otherMiss == replay.otherMiss && c.writeDrops == replay.writeDrops &&
                        c.forwarded == replay.forwarded,
                    "schedule diverged");
            fault = c.firstFault != Never;
            if (a.flipAt != Never)
                require(c.damaged && !c.stale, "bit flip escaped");
            if (a.omitAt != Never)
                require(c.stale && !c.damaged, "old generation escaped");
            if (a.stallUs >= 250000 && a.depth == 8)
                require(c.writeDrops && c.mainMiss && c.lateCompletions, "stall not observed");
            capacity = length * Bytes;
        } else {
            Resident memory(length, capacity, head);
            render(id, length, ticks, head, echo, memory, oracle, seams, probes, events);
            for (Word i = 0; i < length; i++)
                oracle.verify(i, memory.ring[i], true);
        }
        const Compare &c = oracle.stats;
        row(takes, id, bank, label(head), int(echo), length * Frames, ticks * Frames, length * sizeof(Audio),
            capacity, ~c.outCrc, c.wrongMain, c.wrongOther, c.wrongRecord, c.wrongOut,
            present(c.firstDifferent), c.peakError, c.finalBad, c.crossings, c.mainWraps, c.otherWraps,
            c.jump, c.seamError, c.clipped);
        std::printf("%-15s %u frames, monitor CRC %08x, differing %u, final bad pages %u\n", id,
                    ticks * Frames, ~c.outCrc, c.wrongOut, c.finalBad);
        std::fflush(stdout);
        if (!fault)
            require(!c.wrongOut && c.firstDifferent == Never && !c.finalBad && !c.seamError, "PCM mismatch");
        else
            require(c.wrongOut > 0, "missing fault signature");
        return ~c.outCrc;
    }

    void full() {
        auto forward = Head::Forward, reverse = Head::Reverse, fast = Head::Double;
        // The small and medium cache allocations leave space for the rest
        // of the app on their respective targets. They are test reservations.
        for (Word pages : {32u, 128u}) {
            bool small = pages == 32;
            Word a = take(small ? "m0" : "m33", pages, pages * 3, reverse, false,
                          small ? "internal-2040" : "internal-2350", pages * 2048);
            Word b = take(small ? "short-file" : "medium-file", pages, pages * 3, reverse, false, "file", 0,
                          "sf2-2");
            require(a == b, "resident/file parity");
        }
        const auto ps = take("psram-echo", Echo, Echo * 3 + 100, forward, true, "psram-model", 8u << 20);
        const auto sd = take("file-echo", Echo, Echo * 3 + 100, forward, true, "file", 0, "sf2-1");
        require(ps == sd, "PSRAM/file echo parity");
        take("loop-reverse", Loop, Loop * 2 + 100, reverse, false, "file", 0, "wav-2");
        take("loop-double", Loop, Loop * 2 + 100, fast, false, "file", 0, "sf2-4");
        take("loop-stall", Loop, Loop * 2 + 100, reverse, false, "file", 0, "wav-2",
             {8, 2000, 250000, Loop - 9});
        take("loop-deep", Loop, Loop * 2 + 100, reverse, false, "file", 0, "wav-2",
             {32, 2000, 250000, Loop - 9});
        take("stall-50", Echo, Echo * 2 + 100, reverse, false, "file", 0, "wav-8",
             {8, 2000, 50000, Echo - 5});
        take("stall-250", Echo, Echo * 2 + 100, reverse, false, "file", 0, "wav-8",
             {8, 2000, 250000, Echo - 5});
        take("deep-250", Echo, Echo * 2 + 100, reverse, false, "file", 0, "wav-8",
             {32, 2000, 250000, Echo - 5});
        take("bit-flip", Echo, Echo * 2 + 100, forward, true, "file", 0, "sf2-1", {8, 2000, 0, Never, 0});
        take("stale-page", Echo, Echo * 2 + 100, forward, true, "file", 0, "wav-1",
             {8, 2000, 0, Never, Never, 0});
    }
    void stress() {
        for (const auto &t : traces)
            for (auto head : {Head::Forward, Head::Reverse, Head::Double}) {
                for (Word depth : {2, 4, 8, 16, 32})
                    for (Word stall : {0, 20000, 50000, 100000, 250000, 500000})
                        schedule(sweeps, "pause", t, head, Echo, 2 * Echo + 100,
                                 {depth, 2000, stall, Echo - 5});
                for (Word write : {2000, 5000, 6000, 6500, 6650, 6670, 6690, 7000, 7500, 7770, 7790, 7810,
                                   8000, 8500, 8890, 8900, 8910, 9000, 10000})
                    schedule(sweeps, "rate", t, head, Echo, 2 * Echo + 100, {8, write});
                // Near the workload limit a 61-second run can finish on the
                // initial reserve. Keep the same trace and repeat for 601 s
                // with both the original and the five-minute tape length.
                const Word nearLimit = head == Head::Forward ? 8900 : head == Head::Reverse ? 7790 : 6690;
                schedule(sweeps, "soak", t, head, Echo, 2 * Loop + 100, {8, nearLimit});
                schedule(sweeps, "long-tape", t, head, Loop, 2 * Loop + 100, {8, nearLimit});
                for (Word cost : {200, 250, 1000, 2000})
                    schedule(sweeps, "overhead", t, head, Echo, 2 * Echo + 100,
                             {8, 2000, 0, Never, Never, Never, cost});
            }
    }
};

void unit() {
    // With one page of read-ahead, a transfer finishing on the boundary
    // must count. One microsecond later the old completion must be discarded.
    for (Word delay : {10000u, 10001u}) {
        const std::vector<Word> times{1000, delay};
        Service<false> reader(2, 2, Head::Forward, {1, 1000}, times, nullptr);
        Inputs in{};
        Audio out{};
        reader.window(in, out);
        reader.window(in, out);
        reader.drain(out);
        require(reader.stats.mainMiss == (delay > PeriodUs) &&
                    reader.stats.lateCompletions == reader.stats.mainMiss,
                "deadline edge");
    }
    require(~update(~0u, "123456789", 9) == 0xcbf43926, "CRC convention");
    Page p{};
    p.seal(100, 123);
    require(p.check(100, 123) == Check::OK && p.check(100, 23) == Check::Stale &&
                p.check(100, 124) == Check::Stale,
            "wrong generation/index");
    for (Word i = 0; i < sizeof p; i++) {
        auto byte = reinterpret_cast<uint8_t *>(&p) + i;
        *byte ^= 1;
        require(p.check(100, 123) == Check::Damaged, "unchecked byte");
        *byte ^= 1;
    }
    require(curve.at(308416) == 6000 && curve.at(308417) == 1909, "knob timing");
    for (auto capacity : {64u << 10, 256u << 10, 8u << 20}) {
        for (auto size : {Echo, Loop}) {
            bool fits = true;
            try {
                Resident ring(size, capacity, Head::Forward);
            } catch (const std::runtime_error &) {
                fits = false;
            }
            require(fits == (capacity == (8u << 20) && size == Echo), "capacity contract");
        }
    }
    bool rejected = false;
    try {
        Scratch file(Loop + 1);
    } catch (const std::runtime_error &) {
        rejected = true;
    }
    require(rejected, "oversized scratch accepted");
    Scratch file(1);
    for (bool writing : {false, true}) {
        rejected = false;
        try {
            if (writing)
                file.put(1, p);
            else
                file.get(1, p);
        } catch (const std::runtime_error &) {
            rejected = true;
        }
        require(rejected, "boundary access");
    }
    file.verifySize();
}

} // namespace tape
int main(int argc, char **argv) {
    using namespace tape;
    std::signal(SIGINT, stop);
    std::signal(SIGTERM, stop);
    try {
        checkpoint();
        unit();
        Suite suite;
        suite.full();
        if (argc == 1)
            suite.stress();
        else
            require(argc == 2 && !std::strcmp(argv[1], "--full-only"), "invalid test subset");
        for (const auto *file :
             {&suite.takes, &suite.probes, &suite.seams, &suite.timings, &suite.sweeps, &suite.events})
            file->flush();
        checkpoint();
    } catch (const std::exception &e) {
        std::fprintf(stderr, "R15 stopped: %s\n", e.what());
        return 1;
    }
}
