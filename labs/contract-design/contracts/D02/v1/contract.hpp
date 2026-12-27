#pragma once
#include <cstdint>

namespace minimidi::d02 {
// C++ source contract under D01. Shared local arrays, never a wire ABI.
// Prepare one binding per directed stream: stable logical endpoint,
// attachment generation, local port map and ownership schedule. Keep the
// map fixed while referenced. Reject stale generations before access.
// RX: HAL produces, Engine consumes. TX reverses roles. Internal edges
// use the same producer/consumer rules. No blocking, allocation or polling.

// Complete short MIDI 1.0, in delivery order. Port indexes the binding's
// local cables (0..255, single port 0). Preserve multiplex order.
// Hex status -> number of used data bytes:
//   80..BF, E0..EF, F2: two. C0..DF, F1, F3: one.
//   F6, F8, FA..FC, FE, FF: zero. Reject all others here.
// Data are 7-bit, unused bytes zero. Adapter expands running status,
// removes packet framing and validates before publication. Keep Note On
// velocity zero distinct even when interpreted as release. No SysEx,
// fragments, arbitrary bytes or MIDI 2.0 in this record.
struct Event {
    std::uint8_t status, a, b, port;
};

// Exactly three 64-byte units per slot. One capacity everywhere.
// Only event[0..count) is live. Initialize/recycle by zeroing count.
// One complete window per directed binding per aligned 32-frame interval.
// Epoch, interval, rate and readiness come from the job or handoff.
// Deliver once, empty count is valid. Missing publication is a miss.
// HAL closes at the planned cut. Later completions (including equality)
// enter the next batch. Never replay a missed slot from history.
// Optional local timing: parallel count bytes of frame offsets 0..31,
// nondecreasing, absent means all zero. Same order, lifetime and commit.
// Preserve offsets across timed paths. HAL has no per-event timestamp.
struct Window {
    std::uint32_t count;
    Event event[47];
};
static_assert(sizeof(Event) == 4 && sizeof(Window) == 192);

// Reject malformed groups before commit (including unbound ports, bad
// offsets or count). If upstream cannot retain refused music, treat as
// loss. D01 applies to future writes and history edits as well as current.
// One scheduled writer at a time. Append whole groups after checking
// count <= 47 and needed <= 47-count. Write records then count, publish
// complete under D01. Count alone is not synchronization. Readers borrow
// const prefixes. Fanout shares them until every reader retires.
// Merge by offset, prepared input order, then source order. Never dedup.
// Raw Thru preserves status. Explicit external channel mapping clears
// the channel nibble internally and assigns it at exit. Route System
// separately. Rewrite port to destination-local port on routing. Merged
// events have no hidden origin. Keep separate paths if identity matters.
//
// Bound input, expansion, queued traffic, fanout and release work offline.
// Reject strict overload. Reserve downstream space and release obligations
// before committing attacks or associated state. On full keep accepted
// prefix intact, refuse whole new group without state change and report.
// Buffered sends may retain ordered work BEFORE the first bottleneck in
// a bounded FIFO, oldest first, only with admitted delay. No overtaking,
// silent truncation or retry loop. On unavoidable loss or a missed release,
// latch fault, inhibit affected attacks and drain tracked sustain/notes
// over reserved live paths. If isolation is impossible invoke Panic.
// Panic flushes queued and future music safely, silences local outputs,
// requests external silence and inhibits music until Resume. Keep control
// live. Distinguish intentional cable cuts from detach. No voice policy here. A route cut gives no implicit release or replay.

// Generic bytes: separate static D01 byte arrays for RX and TX, not MIDI
// tracks. Each has prepared power-of-two byte capacity 1 <= B <= 2^31, and
// independent uint32 produced/consumed totals starting at zero. One owner
// per total. Used = unsigned produced-consumed (mod 2^32), in [0,B].
// Index = total & (B-1). Transfer at most prepared service quota and
// available space/data, split at wrap. Publish actual contiguous progress
// only after writing, retire only accepted bytes. D01 ordering per range.
// Full/empty makes zero progress. Preserve suffix for later. Report
// involuntary loss and resynchronize framing. NUL is data. Framing,
// fragmentation and parsing belong above this stream or in adapters.
//
// Detach: close grants, invalidate session, discard partial and pending
// transport data, drain owned musical obligations via surviving bindings.
// Report unreachable sinks. Quiesce both sides including DMA before reuse.
// Rebind empty with fresh generation, no old replies or traffic.
} // namespace minimidi::d02
