# D02 refinement · Review decisions

Both first reviews requested changes against 6ed657eae10ef4eda6f2d2c0b00bffba95d2bb24. The exact planner and runtime pins are in handoff.json. Both trace to D01-final 1849d20afadfa6b5a44754b4488567036c44d024 and D01-listen ddf8575bb5a8ba5f745f234f2167a1013cba664c. Their D01 headers match. Keep the [draft evidence](../v1/analysis.md), agreed architecture and one 51-event format.

## Planner 1 and runtime overflow · accepted

The former fallback showed retention but could reorder or duplicate messages. Remove it. MidiWindow::fits checks two worst-case counts without overflow. Count simultaneous expansions, pending releases, sustain and repeats before accepting attacks. For larger merges check each intermediate before summing. The fixed 48 + 4 candidate fails at preparation. The executable also forces the runtime refusal and discards the old trial. A separately planned display takes the independent CC. The instrument gets 48 + 3 in stable order with the final release once.

This costs a planner check and no new playback traversal. The demonstration filters four events twice and copies four matches before the 51-event merge. Producers already wired separately can avoid that split. If all 52 must share order, reject the configuration. An alternate 102-visit sink interface would add a second workload rule. R225 and R242 motivate preflight. R256's 129 releases need at least three empty windows with explicit latency permission. Unexpected ingress still needs bounded retention or a reported fault and owner cleanup.

## Planner 2 and runtime lifetime · accepted

Pair, access and detach document direction, non-consuming access, empty publication, clearing and view retirement. The example verifies a silent second block, then an independent pedal message surviving keyboard detach. Byte queues persist. A session check cannot revoke a copied port or a pointer. Before reuse, release affected ownership and retire or invalidate staged events including D01 future slots. End all external borrows after confirmed quiescence. This avoids generation fields per event. Serialized endpoints still require external staging and synchronization for concurrent IRQ, DMA or peer use. Budget FIFO, cancellation, barriers, bus delay and owner service independently. R209 and R278 establish no general deadline.

## Planner 3 · accepted at preparation

preparePort checks the wide index once. Tests accept 255 and refuse 256 without mutation. The planner enforces graph uniqueness. The Byte hot path assumes prepared input. The first planner probe deliberately bypasses preparation and still demonstrates C++ narrowing to zero. A wrapper on every port would change all bindings. The checked setup helper leaves the event layout and per-event cost unchanged. Message::release means note release only. Budget controller releases too.

## Runtime grouping, routing and cost · accepted

Resolve once for a same-block group, preflight room and append in offset order. The example uses one edit for 48 future events and a single checked RX binding for the chord. Keep absolute schedule for isolated cues. Prefer const fanout. For adjacent sources sized 48,1,1,1 a left fold writes 49 + 50 + 51 = 150 records. Grouping the last three first writes 2 + 3 + 51 = 56. Either uses two scratch windows and keeps left-before-right ties. This is a fixed planner choice, with no runtime sorting.

Local clear changes one count. D01 clears 256 bytes per step (384000 bytes/s at 48 kHz), up to 2048 on eight-slot recovery. Budget 512 MIDI payload bytes or two 66-byte queues for duplex plus metadata. Byte cursors fit 0–64 and save 12 bytes per serial endpoint versus v1. A full command passes through two 64-byte copies. Detach resets both directions off the playback path. No new parser, allocation, format, profile or queue variant.

## Pico arithmetic and measurements

The constexpr note helper computes MIDI positions and rejects invalid octaves or keys. No frequency conversion or floating-point DSP is needed here. Keep 64-bit arithmetic at registry setup and absolute clock boundaries. Use byte payloads and cursors, 16-bit event and byte loop counters. C++ promotes small operands and Arm uses register-width address arithmetic. There is no sample loop or claim of exclusively 16-bit machine instructions.

Arm GCC 12.2.1 at -Os, Thumb, C++17, with three external C wrappers calling write, merge and select on references, measured by arm-none-eabi-nm -SC. Sizes below are object body bytes, excluding linked helpers.

| CPU | write v1 → v2 | merge v1 → v2 | select v1 → v2 |
|---|---|---|---|
| M0+ | 50 → 70 | 154 → 176 | 66 → 72 |
| M33 | 54 → 64 | 144 → 184 | 62 → 72 |

Explicit field copies removed the M0+ probe's per-record memcpy call. Narrow counters and explicit copies increase code size. Keeping native unsigned counters instead measured 68/172/70 and 60/180/70 respectively. Prefer the smaller data widths for this Pico proposal. Verify linked timing before claiming speed. The full demo still references memset, printf and unwind support plus memcpy on M0+. Charge linked helpers, stack, SRAM placement and bank contention to the target.

## Reproduction and limits

Run the [native example](README.md) from v2. The following runs also matched its trace.

```sh
c++ -std=c++17 -O2 -fsanitize=undefined -fno-sanitize-recover=all examples.cpp -o checked
./checked
em++ -std=c++17 -Wall -Wextra -Werror -O2 examples.cpp -sENVIRONMENT=node -o demo.js
node demo.js
for cpu in cortex-m0plus cortex-m33; do
  arm-none-eabi-g++ -mcpu=$cpu -mthumb -std=c++17 -Wall -Wextra -Werror -Os -c examples.cpp -o "$cpu.o"
  arm-none-eabi-nm -u "$cpu.o"
done
```

GCC 12.2.0, Emscripten 3.1.64 and Node 22.24.0. Both first-review clients also exited zero with GCC C++17 warning flags. Extract reviews/{planner,runtime}-1/client.cpp via git show at the respective pins. Change only the planner include from D02/v1 to D02/v2 and compile with -I../.. from v2. Compile runtime with -I. Planner observed burst 51, rejected release and preserved two records. Runtime observed release before velocity 111, full rejection and cleared TX.

V03 should repeat ordered pressure, fanout, tie, detach and grouped processing across PC/WASM, Pi, mobile and RP2040/RP2350. Tracks and Rhythm retain prepared seed decisions through retries, offsets 31/0 and flip offset 24. V08 still needs repeated and missing flips, sustained B, stale releases, independent Tracks chords and compensated remote timing. No physical timing, concurrent execution or audible playback qualification.

A temporary host sweep verified stable order and every event field or unchanged rejection for all 2704 input-count pairs. Compile checks accepted C−1 and G9 (0 and 127) and rejected G♯9 (128).
