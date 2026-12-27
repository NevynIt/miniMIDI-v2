# R223 · FW-L01 v1 · One block later

[Open Patchbay’s binding replay](https://ai.dweomyr.it/minimidi/patchbay/r223/). Choose Before snapshot, then After snapshot. Step once from frame 288000, then jump to Chord release. Compare Keep A. The page runs the C fixture in WASM. The visual probe is silent. The CSV download exposes all three passes.

**Can two cables move together without copying a source or changing a block already dispatched?** Yes under a serialized Engine boundary. Across 4953 blocks the two sink selections agreed, both PCM readers borrowed the exact writer address, MIDI readers shared the ordered input, and independent cursors left the monitor untouched. No injected releases. Every pass delivered exactly 11 track messages to the selected guest plus a separate monitor view.

| Request | Frame 288000 | Frame 288032 | Still held by A after 316800 |
|---|---|---|---|
| Before snapshot | B, revision 2 | B | A3 C4 E4 |
| After snapshot | A, revision 1 | B, revision 2 | A3 C4 E4 C5 |
| Keep A | A, revision 1 | A | A4 |

A misses the old chord’s releases when B takes over. A late cut also strands C5. This is the cable policy from Patchbay ADR 0002. Explicit cleanup belongs to a performer or processor. No sink ownership, chase, panic, mixing or event merging runs here.

## R282 import

Use labs/patchbay/r223 at the staged REVISION. Baseline 9532942c3dc53af1ca92be8706f7b59126334baf, plan 603a5a2, architecture 3a51b72. Build binding.c once as C11, expose binding.h to C or C++. Include and link the existing providers below once. No fixture, runner, UI or scheduler implementation in the provider.

| Staged root under /mnt/data/Firmware | Pin | Use |
|---|---|---|
| R204 | 1ce55d19b1374744b0a157f0f4a245b5cda60c47 | Probe Hub include/fw.h v1 |
| R206 | f5dd8a61ae2b2f1b7732eac1d176ec4bc006487d | Sequencer clock.h and clock.c v1 |
| R207 | 86442b88bbe4343264970956275af80274d29577 | Audio Buffers memory.h and memory.c v1 |

1. Prepare off the playback path. Supply 1–16 distinct output and input slots per direction, PCM16 mono or ordered FW MIDI, with authoritative job ranks from one fixed admitted schedule. Supply 1–4 complete alternatives with 0–16 edges each. Lower ranks run first. Every edge needs matching kind, strictly earlier producer and a single writer per input. Invalid alternatives leave the destination untouched. Use separate input slots on explicit P01/P03 jobs to combine streams. A delayed return needs an independently prepared earlier source. The planner owns slot identity, ranks, availability, rate, timing and lifetime validation.
2. Keep the successful plan immutable and resident. Call l01_start with the first R206 tick before dispatch. Alternative 0 starts at revision 1. One Engine owner serializes requests and boundaries. Use l01_request as fw_callable with the engine pointer and zero-based alternative. Zero means success. Same active choice is a no-op. One pending change maximum, busy rejects a second request. No allocation, waiting or retry. Marshal other cores’ requests to this owner.
3. At each eligible 32-frame tick, call l01_boundary once before dispatch. It consumes a pending selection and emits one complete snapshot. Duplicate, skipped, wrong-rate or wrong-epoch ticks fail without consuming it. Restart at a stopped boundary for a new epoch. Publish the snapshot through the Engine dispatch barrier and keep it immutable until every reader retires. Do not race writes to the engine or reuse the snapshot in place. The fixture models this barrier sequentially.
4. After producer publication, pass one payload per source to l01_open per sink with a zeroed distinct view. A disconnected sink returns L01_DISCONNECTED. Skip or defer failed acquisitions. Use the PCM pointer for 32 samples or the MIDI pointer for 0–16 events. Hold the MIDI block and event bytes stable for the whole window. The caller must fence DMA and epoch changes. Each view owns its cursor. Never copy a live lease. Close each successful view once before advancing R207 or retiring data. No implicit mix, copy or conversion. See trace.c for the complete call order.

## Acceptance and limits

Run here with the pinned staged siblings, GCC, Emscripten clang, Node, Arm GCC and Playwright Chromium.

```sh
bash check.sh
node browser.cjs
# Hosted origin inside the lab container
node browser.cjs http://$(hostname -I | cut -d' ' -f1):8109/
```

check.sh verifies producer manifest hashes and files before compilation. It compares sanitizer-enabled native and freestanding WASM output to golden.csv and verifies the embedded module. Use bash check.sh refresh only to update the page after source changes. tools/web.sh copies the page into dist/r223. The existing server uses python3 -m http.server 8109 --bind 0.0.0.0 --directory dist from labs/patchbay. Verified entry, page and JS via container origin. Browser checks intercept the menu URL. Authenticated edge outside scope.

The test double uses a PCM ramp, monitor and held-note bitsets. trace.c takes the R06 glasshouse-1 straight track 0 events from r06/results/trace.csv orders 13–15, 22–24, 26 and 29–32. It reuses the grouped cut in r06/group.hpp and R158’s 16-port limit, replacing the older 48-frame transport with R206. No unrelated score tracks or effects. Golden columns are mode (0 before, 1 after, 2 keep), absolute frame at 48000 Hz, revision, audioB, midiB, guest event count, cumulative guest events, A and B masks (bit zero MIDI 57), guest sample 31, monitor sample 0. The fixture checks every block, exporting seven landmarks per pass.

test.c exercises maximum fanout and event count, overflow, busy edits, invalid late alternatives, incompatible kinds, equal/reversed order, MIDI and PCM fan-in, stale clocks, lease exclusion and recovery. evidence.txt and browser.txt record the runs.

**Resources.** Fixed tables, no heap, no voices or internal events. Preparation checks at most 64 edges and writes at most 64 bindings plus 64 initial empty slots. Runtime calls have no binding loops. One open uses at most one R207 acquisition, one input lookup or one mismatch release. A close releases at most once. System budget must include every consumer and dispatch overhead. Arm GCC 12.2.1 Thumb -Os freestanding gives 1008/946 bytes text on M0+/M33, zero provider data/BSS. Caller RAM in bytes on both targets is 199 scratch graph, 83 plan, 40 engine, 48 per snapshot and 40 per view plus payloads and producer storage. Request stack 8/0, boundary 48/32, open 24/24 plus reader 32/12. See evidence for object hashes and individual static stack entries.

**Unqualified for strict deployment.** Cross-compilation only, no target clock, cycles, hardware, concurrent Engine barrier or WCET tested. For PB use, keep reachable binding helpers, R207 reader/input/release, atomic support, plan, snapshot, views and all payloads in audited SRAM. Combined objects still need memset and M0+ atomic helpers. Audit linked placement and runtime helper bounds before admission. No universal cross-core or DMA guarantee. Shared checks 2 and 4 need held-note routing and render replay on any of the nine targets that adopt this provider. No firmware release or parity change.

MIT · NevynIt. Shared provider copyrights retained in LICENSE and the embedded page.
