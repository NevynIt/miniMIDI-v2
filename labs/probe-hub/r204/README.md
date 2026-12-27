# FW-T05 · 32-frame experiment contract v1

[Inspect a live trace](https://ai.dweomyr.it/minimidi/probe-hub/#r204) · [Golden CSV](golden.csv) · [Build evidence](evidence.txt) · [Consumer result template](RESULT.md)

**Question.** Can a consumer exercise one PB, RR or synchronous callable in isolation and reproduce ordered event windows without a player, device or wall clock? Yes, within the following fixture limits. This freezes a source-level experiment interface. Binary packaging, scheduler policy, endpoint protocols and timing qualification remain separate.

## Import and replay

From `labs/probe-hub/r204` or the unpacked handoff, run **`bash check.sh pc`** with GCC, G++, Bash, sed and diff. This builds and runs three independent executables, tests the runner and compares every PC result against the checked-in CSV. A changed PB word must fail comparison. No network, external sources or build system required.

- Include [fw.h](include/fw.h) alone to implement an entry in C11 or C++17. See [pb.c](examples/pb.c), [rr.c](examples/rr.c), [call.c](examples/call.c) and [independent invocations](tests/independent.c). For example, `gcc -std=c11 -Iinclude -I. -DPB tests/independent.c examples/pb.c -o pb && ./pb`.
- For a complete trace copy both headers and [runner.c](runner.c). Compile the latter as C11. Provide three callbacks in `fw_entries`, one common state pointer, a read-only `fw_fixture` and separate caller-owned `fw_row rows[FW_BLOCK_CAP]`. Call `fw_run(&entries, &state, &fixture, rows)`. Use the example doubles for missing providers with compatible state or supply simple adapters. [demo.c](demo.c) is the worked caller. No callback pointer or borrowed view may escape its invocation.
- Compare a captured CSV with `diff -u golden.csv build/native.csv`. Exit 0 means exact match, 1 means different, higher means an error. Replays never rewrite the oracle. Treat a fixture or expected-output change as a reviewed input change.
- `bash check.sh` additionally runs ASan/UBSan, Node parity and generates build/trace.html with Python 3 and freestanding Clang (set WASM_CC if needed). `bash measure.sh` adds Arm GNU object and stack reports. In this checkout only, `python3 embed.py --publish` after a full check refreshes the existing static page. `/opt/browser-venv/bin/python tests/browser.py http://$(hostname -I | awk '{print $1}'):8113` checks the served demo in muted Chromium. No service changes.

## Fixture and trace

[Cases](cases.h) are portable C initializers. Version 1 fields in order are version, positive integer Hz, aligned uint64 first frame, 1–4 blocks, input count and up to 16 pairs of absolute frame and channel message. Use status 0x80–0xEF and two 7-bit data bytes, zero-pad the unused byte of program change or channel pressure. No System or SysEx fixture here. No struct dumps or native pointer serialization.

The runner preflights the entire input before dispatch. Each half-open window [first, first + 32) accepts at most four messages. A tie keeps file order. The clock advances exactly 32 audio frames per iteration, including empty windows. Input must be nondecreasing. The exclusive end must fit uint64. Invalid input leaves state and output untouched. Return values are 0 OK, 1 version, 2 range or missing callback, 3 order, 4 capacity, 5 data. Status codes describe fixture validation only.

One block runs PB once, the harness calls the synchronous function once with the PB observation, then RR gets one turn. The callable has no autonomous slot. Entries return uint32 observations. Only the test driver uses individual timestamps to distribute events. The PB receives one ordered borrowed batch without timestamps. The offset survives in the trace for inspection. No model of DMA lead, admission, IRQs, deadlines, or delivery latency.

Golden rows are unsigned decimal CSV in case and block order. The first frame is split high then low at bit 32. Each of four event words packs offset, status, a, b from most to least significant byte. Unused words are zero. Refusals emit one sentinel row with zeros after result, never a partial trace. PB folds frame low words then ordered message words by XOR and multiplication modulo 2³². CALL XORs the PB word with its upper half. RR consumes one of two pending turns until idle. Moving a message inside its window can change only its recorded offset. Moving across a boundary changes the batch.

## Reuse and scope

Plan 603a5a2, architecture 3a51b72 chapters 02 and 08. R204 adapts original MIT test inputs, with no copied player or audio engine. The test implementations are explicit doubles.

| Case | Stimulus and expected result |
|---|---|
| 0 | Frames 0, 31, 32, 63 → counts 2, 2, 0. Interactive move to 32 yields 1, 3, 0, preserving both CCs in order. |
| 1 | Probe Hub R26 4187cacebbd4, r26/route.hpp Switchback CC1 at 19550 → offset 30. |
| 2 | DSP-VM R159 02345b589855, r159/example.cpp first three attacks. Map slot 10 to channel 10, keep both attacks at 48 in order. |
| 3–4 | Virtual Rig R178 e440397, staged actions.inc Note actions at 48 and 3103 in separate windows. Preserve release velocity 42 and the serialized caller order. |
| 5–7 | Reversed input, fifth event in a batch, and frame at exclusive end → ORDER, FULL, RANGE. |

Native and WASM agree on 12 emitted blocks and three refusal records. Extra contract tests cover 44.1 kHz across 2³² frames, the full 4×4 workload and 12 atomic refusals. Chromium checked all cases, boundary change and reset at 360 and 1280 px on the container-facing Labs server. No external authentication check. Affects PC test consumers and the Probe Hub workbench. Relevant future shared checks are ordered input and recovery (2 and 5). No shared player behaviour or target release changed.

## Footprint and qualification

GCC 12.2, -Os, bytes. Columns give object text / own static stack from size and -fstack-usage. Data and BSS zero for all four objects. One dummy state word, no provider heap. No PCM, channels of audio, voices, output ports or async queues. Caller supplies fixture and result storage. PB loops 32 + at most 4 times. CALL and RR have constant work, zero nested calls. One result word each. PB reads the clock and up to 12 message bytes. RR changes only pending.

| Target | PB | RR | CALL | Runner |
|---|---:|---:|---:|---:|
| x86-64 | 137 / 8 | 61 / 8 | 56 / 8 | 667 / 128 |
| Cortex-M0+ Thumb soft float | 76 / 20 | 14 / 0 | 6 / 0 | 508 / 112 |
| Cortex-M33 Thumb soft float | 76 / 20 | 12 / 0 | 6 / 0 | 474 / 96 |

Native demonstration executable text/data/BSS 5283/624/256 bytes including host scaffolding. WASM 1925 bytes. Arm object checks show no undefined helpers. A target would have to place the entries, literals, resolved callbacks, state, view, batch, clock and stacks in internal SRAM and verify placement after linking. No target image linked, placement or end-to-end stack high-water measured. No target clock, interference profile, observed duration, emulator instruction count or WCET bound. **Strict timing unqualified.** Reuse the template for each concrete provider.
