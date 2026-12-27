#pragma once
#include <cstdint>

namespace minimidi::d02 {
// C++ source contract under D01. Shared local arrays, never a wire ABI.
// Prepare ownership per direction. Fixed internal edges use D01 lifetime.
// Replaceable endpoints require stable ID and fresh attachment generation
// (share across directions detaching together). Reject stale use. Only
// multiplexed ports need a map. Pin it until retirement.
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
// Bind timing once per region. If present reserve one offset byte per
// possible live record per slot (47 unless proven tighter), same D01
// geometry, lifetime and commit. Live offsets are nondecreasing 0..31.
// Absent means zero. Reject paths losing required timing. No required HAL timestamp.
struct Window {
    std::uint32_t count;
    Event event[47];
};
static_assert(sizeof(Event) == 4 && sizeof(Window) == 192);

// Bound ingress bytes/packets examined per service even on invalid input.
// Validate count before indexing and new records at the trust boundary
// (including ports, data and offsets). Reject malformed work before commit.
// One scheduled writer at a time. A group belongs to its producer. Before
// consuming input or changing state, preflight all coupled destinations
// through first refusal or guaranteed retention, including release capacity.
// Include prior deposits. Require count <= 47, needed <= 47-count and
// enough timing storage. Commit input consumption, outputs and dependent
// state together. On refusal report, leave all unchanged and retain at
// owner. A published prefix has no group markers. If atomicity must cross
// it guarantee downstream service or reserve the whole input window as
// one unit. Reject plans requiring subgroup reconstruction.
//
// Order by offset, prepared input priority, then source order. Never dedup.
// Append only if already ordered including future deposits. Otherwise
// retain separate sources for one bounded ordered merge or reject.
// Write records and offsets then count. Publish under D01. Count alone
// is not synchronization. Fanout borrows const prefixes through retirement.
// Never insert under readers. D01 also governs history and future edits.
// Raw Thru preserves status. Explicit external channel mapping clears
// the channel nibble internally and assigns it at exit. Route System
// separately. Rewrite port to destination-local port on routing. Merged
// events have no hidden origin. Keep separate paths if identity matters.
//
// Bound expansion, fanout, validation, merge, queues and cleanup offline.
// Strict timing is direct. Reject strict overload. For delay-tolerant
// sends buffer before the bottleneck. Prove bounded backlog, service gap
// and delay: every intact FIFO head must fit residual sink service after
// reservations by deadline, including releases behind it. Preserve offsets,
// ties and FIFO together. Hold conflicting newer work within its own bound
// or reject. No bypass, retiming within a block or retry loop.
//
// On unavoidable loss (including inability to retain) or missed release,
// latch fault and inhibit affected attacks. On loss or source detach close
// affected admission. Suppress revocable dependent attacks throughout
// queues and future slots, retire reservations under D01. Include every
// irrevocably granted attack (even IRQ/DMA) in ordered sustain and note
// cleanup AFTER it at each surviving sink. Respect freezes and account
// through last sink. Prove isolation before destructive merge if scoped
// recovery required. If recovery cannot be isolated invoke Panic.
// Panic safely flushes queued and future music, silences local outputs,
// requests external silence and inhibits music until Resume. Keep control
// live. Intentional cable cuts give no implicit release or replay.
//
// Generic bytes: separate static D01 byte arrays for RX and TX, not MIDI
// tracks. Each has prepared power-of-two byte capacity 1 <= B <= 2^31, and
// independent uint32 produced/consumed totals starting at zero. One owner
// per total. Used = unsigned produced-consumed (mod 2^32), in [0,B].
// Index = total & (B-1). Snapshot peer progress once per contiguous
// grant under D01. Keep each outstanding range reserved until retirement,
// even when totals are unchanged. Use one grant at a time per cursor.
// Limit by space/data and one prepared quota across at most two spans
// at wrap. Stop on a short first span. Publish only actual bytes written,
// retire only accepted bytes. No wait for completion.
// Full/empty makes zero progress. Preserve suffix for later. Report
// involuntary loss and resynchronize framing. NUL is data. Framing,
// fragmentation and parsing belong above this stream or in adapters.
//
// Detach: close grants, invalidate session, discard partial and revocable
// transport data, drain owned musical obligations via surviving bindings.
// Report unreachable sinks. Quiesce both sides including DMA before reuse.
// Rebind empty with fresh generation, no old replies or traffic.
} // namespace minimidi::d02
