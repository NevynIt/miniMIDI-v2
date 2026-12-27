# Native consumer review · pass one

**Approve.** No missing common operation surfaced.

## 1. Independent extension

I built a polarity-crossing counter to inspect a signal across block seams. Its state remembers the last nonzero sign. A positive final sample, three silent frames and a negative sample must register a crossing. A later positive sample adds another. The analyzer uses the same D03R C entry convention as the synth but borrows one read-only input and writes a separate count.

In examples.cpp a live slot rejects replacement. After stop the retired voice returns stopped and the owner discards its destination. The staged analyzer rejects a null count binding during activation. The slot stays inactive. Restaging with a valid setup recovers and produces counts zero and two. No partial activation is published.

## 2. Remove the examples

CHECKS.md compiles the header in isolation with D03R, D02 and D01. The consumer owns all policy, typed jobs, the C helper and linker section placement. Catalogue IDs are local fixture entries. Symbol 1 is the pulse helper, 2–4 the voice prepare, stop and PB entries, 5–7 the analyzer equivalents. The schema numbers distinguish their layouts. Only the helper call is imported by the voice.

## 3. Coverage

| Shape | Evidence |
|---|---|
| P08 voice, P13 rack, P20 native boundary | Two x86-64 links place pulse at 0x600000 and 0x700000. One voice PB body per link serves three distinct phases with steps 3, 4 and 5. All 192 samples per run match the expected phase. |
| P01 routing by composition | The block owner rotates destination views before block one. No relink, restage or phase reset. D08 route selection and MIDI release semantics remain upstream. |
| P18 analysis | Executed the stopped replacement and cross-block sign test. |
| P19 interpreted processing | By inspection backend selection and Lua qualification stay with their owners. No interpreter or live timing claim. |

Tracks and Rhythm may use the same compatible binary with distinct prepared data and independent contexts. Keep old package and asset generations pinned through retirement. File readers and exporters own original bytes, opaque fields and explicit loss reporting. No Circuit file replay or V08 here.

The host linker resolves direct calls. The executable invokes linked C functions only. Slot copies extracted sections to a separate aligned scratch array modeling each selected pool in turn. That array is never executed. These trusted inputs exercise the public projection and lifecycle. They do not validate a full interchange manifest, digest authority, firmware relocation subset or loader. A real plan must audit exact exports, call targets, data, stack, SRAM closure and cache visibility. No Arm portability follows from the host links.

## 4. Planner uniformity

admit applies check, per-instance cell accounting and Pool::fits to both shapes. Static checks reject a wrong machine and missing helper. Two cells cannot hold three independently aligned contexts. Each job uses one 64-byte cell. Both padded residences require one contiguous 2048-byte unit. A plan/base mismatch leaves the sentinel unchanged. External setup records, output cells, views, stack and scheduler storage are additional. Pin all rows, setups, code and contexts through stop. Quiesce before changing the mapping. Link dependencies alone do not authorize initialization cycles or recursive execution.

## 5. Unused cost

Host jobs are 16 bytes each before alignment. Slot is 24 bytes. Three voices share a 310-byte linked prefix including spacing and use three cells. The analyzer alone has a 214-byte prefix and one cell. PB resolves one port view per call and performs 32 direct helper calls per voice or scans 32 signed inputs in the analyzer. No catalogue lookup, allocation, relocation or Slot check occurs inside either kernel. The rolling checksum is diagnostic only. Inclusive D04R timing and D06 admission require separate linked evidence. Repeat digital checks for WASM and qualify physical builds independently.
