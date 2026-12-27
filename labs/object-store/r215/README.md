# R215 · FW-E02-ASYNC v1 · Object Store

Can one client hand work to a delayed worker, consume only a published range and safely reuse a slot without waiting? **Functional pass** for the single-client, single-worker contract below. Target timing remains unqualified.

[Open the live queue](https://ai.dweomyr.it/minimidi/object-store/?async) · [Golden trace](golden.csv) · [Build and resource results](evidence.txt) · [Browser check](browser.txt)

Select Success. At the amber tile, the worker has copied all 64 bytes but the client reads zero and cannot retire. Next publishes the range. Go to reuse rejects the old token. Try cancellation and failure at the same delay. The page runs the compiled provider in replay.wasm. Standalone index.html also works offline. The hosted lab origin was checked on port 8105 with muted Chromium including mobile width. No authenticated edge or device access.

## Import

Use async215.h and async215.c from labs/object-store/r215 on labs/object-store at the staged REVISION. Compile as C11 with GCC or Clang and link from C or C++17. Include and link R207 memory.h and memory.c at labs/audio-buffers 86442b88bbe4343264970956275af80274d29577. Include R204 include/fw.h at labs/probe-hub 1ce55d19b1374744b0a157f0f4a245b5cda60c47. No runner in production. Version checks are compile-time. These MIT providers and the existing R138 session and R161 lifetime rules informed this split. Source plan 603a5a2, architecture 3a51b72 chapter 08. No clock provider required.

From this directory with the two verified sibling handoffs in /mnt/data/Firmware:

```sh
bash check.sh
python3 embed.py
node browser.cjs
```

Set FIRMWARE to relocate the dependency root. check.sh verifies both manifest digests and contents, runs GCC ASan/UBSan, compares all native and WASM rows and the exact WASM binary, runs a threaded C++ consumer, the FW-T05 runner and Arm object checks. Use the same installed Emscripten clang and Arm compiler for byte identity. Only maintainers updating the reference should pass seed. Browser check expects the existing Object Store server. Its normal web/build.py integrates the same static trace. No other player build required.

## Ownership contract

- Setup once with aq_init on a new queue and a valid arena with four free 64-byte cells. Keep both addresses stable. Never copy a live queue. Tokens are local to this instance and lifetime. Before destroying or reinitializing, quiesce both owners and discard all callbacks and handles. Generation exhaustion returns ERROR permanently at that slot rather than aliasing a prior token.
- Client owns submit, poll, cancel and retire. Worker owns take, cancelled and finish. One serialized, non-reentrant caller per side. Different sides may overlap. Route IRQs and external completion callbacks to the worker before calling this API. Use distinct queues per owner pair. All pointers and declared capacities must be valid, with outputs distinct from queue storage. Use aligned coherent CPU memory and target-qualified acquire/release support.
- Submit a nonzero session, application-defined op, uint32 offset and positive byte length with representable exclusive end. Compare returned session against current media before consuming. aq_submit copies up to 64 input bytes synchronously for writes, or passes NULL for a read. aq_submit_span lends a distinct external buffer (tested through 2048 bytes) with no copy. Its capacity must cover length. After ACCEPTED do not touch the buffer except through a ready borrow until retired. No other slot may alias it. BUSY and ERROR transfer nothing and leave the token output untouched.
- Four slots in submission order. A busy head can apply backpressure even if later slots have retired. Retry on a subsequent eligible turn. aq_take claims one queued descriptor FIFO. Completion order may differ. Fill every requested byte before reporting full length. After final access call aq_finish exactly once. Short, zero or excessive counts publish failure. Finish ACCEPTED acknowledges delivery of the terminal status. Duplicate or stale finish returns ERROR. Never dereference a saved pointer after finish. A token check cannot stop an outstanding DMA write.
- Only AQ_READY gives a read-only [offset, offset + length) and data pointer. BUSY, ERROR, CANCELLED and FAILED clear range output. End a borrow before cancel or retire. A cancel revokes consumption even if finish raced ahead. It cannot undo external side effects. A queued or active cancellation still needs worker take and acknowledgement. Until then poll and retire return BUSY. Never free a stalled buffer on timeout alone. A worker can check aq_cancelled and finish with zero after safe abort. Retire a terminal token once to recycle. No client waits inside the API.
- State release/acquire transfers request metadata and copied input to the worker, then completed bytes back to the client. Only the client assigns generations in FREE. Worker checks ACTIVE before reading the matching generation. Cancel uses a separate atomic flag. No shared read-modify-write, spin, lock, allocator or implicit dependency on worker progress.

## Replay and limits

[example.c](example.c) runs the actual R204 PB → Callable → RR sequence, 48 kHz, 32 frames, zero MIDI events, ports or voices. PB submits once or polls once, the callable retires at most once including one internal poll, RR executes one delayed.h test-double step. First observed READY at frame 96. The double takes one job, defers one turn per delay unit, stages at most 64 bytes per turn then publishes separately. Byte i equals (offset + i + session) modulo 256. Its delay is a turn count with no wait loop. Real transfer latency is unbounded.

[trace.c](trace.c) uses a separate scripted order. Four initial submits, then one worker step per block after block zero, one further submit attempt, one poll and scheduled retire or stale-finish probes. 25 delays × 3 modes give 1,350 matching rows. Mode 0 succeeds, 1 cancels after staging, 2 reports failed transfer. Worker codes 0–5 mean idle, take, defer, stage, finish and abort. Status 0–5 means accepted, busy, error, ready, cancelled and failed. −1 means no call. Ranges are observed before retirement. The trace is an isolated prefix with no live worker after replay.

[check.c](check.c) tests guarded storage, bad ranges, FIFO, saturation, reverse retirement, cancellation before take, during work and after publication, full and short completions, 60 delayed turns plus 32 chunks, generation exhaustion and stale completion against a new ACTIVE slot. [consumer.cpp](consumer.cpp) checks 100,000 transfers across two threads. Host-only retry loops apply load outside provider calls.

**Resources.** Each API call examines one slot. Only inline submission loops over data, at most 64 bytes. Setup clears four R207 cells and initializes four slots. No heap. Arm Thumb Cortex-M0+ and M33 GCC 12.2.1 -Os freestanding objects each have 818 bytes text and zero static data/BSS. Caller supplies 152 bytes queue plus 256 bytes cells, 8 bytes/token, 28/job, 16/range, optional 44-byte double and any external buffer. Host queue 200 bytes. Conservatively summing provider frame reports gives 72/68 bytes on submit and 64/56 on retire for M0+/M33, excluding caller, interrupts and setup. Only setup references memset and mm_reserve in these objects. Checksums and compiler frames are in evidence.txt.

No runtime entry is admitted for strict PB. Keep reachable provider code, helper calls, literal pools, buffers, descriptors, stack and caller paths in SRAM. Final placement, barriers, DMA/cache handling and interference require the integrating owner’s linked audit. No target clock, cycle measurement, emulator instruction count or WCET bound claimed. No physical service, fairness or completion deadline proven. R238 can bind real transfer semantics to op and session. R240, R261, R262 and R269 must choose per-turn budgets, queue-full policies and stale-session handling. Shared replay checks 4–6 concern staging, recovery and exchange across all nine profiles. No shared player behaviour changed.
