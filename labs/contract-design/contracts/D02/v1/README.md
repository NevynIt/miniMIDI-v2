# D02 · MIDI events and communication streams · draft

[Header](contract.hpp) · [Examples](examples.cpp) · [Research](analysis.md) · [D01](../../D01/final/contract.hpp) at 52edc411c59def4a91b763007897953d77e2560d. No other predecessor. Proposed layout, no changes to D01.

```text
HAL RX → closed window → map / merge → shared window ┬→ recorder
                                                    └→ instrument
Engine → separate output window → HAL TX
CDC RX → bytes → bounded command owner → bytes → CDC TX
```

**Why 47?** One event needs three MIDI bytes and one local port byte to keep interleaved cables in arrival order. A 32-event score burst needs 128 bytes before count. With a native 32-bit count the smallest whole allocation is 192 bytes. Its spare space fits another 15 events at no added allocation. All modules accept this layout. A plan can prove smaller traffic for costing, without changing array sizes. A 47-event bound says nothing about polyphony. Only the valid prefix is read or written.

## One block on a cooperative core

1. HAL publishes ten complete Note Ons for block 100. At 48 kHz the 32-frame interval starts at frame 3200 and ends before 3232. With no offsets all ten apply at frame 3200. The batch uses 40 payload bytes and leaves 37 places. A completion exactly at the ingress cut belongs to the next batch. A physical adapter may require earlier capture and explicit lead to meet this schedule.
2. In a separate run A delivers 92 3C 00 at offset 5 and F8 at 31 (hex messages). B delivers 94 3C 63 at 5. Route both channels and the separate System connection to one local input. Tie order A then B releases C4 by zero velocity, retriggers it, then delivers clock. Never change that release to 80. Raw Thru instead keeps each original status. A two-way merge visits three records and writes three. Two synchronous readers share one result. Preserve distinct inputs if the recorder needs attribution.
3. A score emits 16 Note Offs then 16 attacks at offset zero. Another 15 single events fit exactly. A sixteenth cannot be appended. A required group of 16 presented together after the score is refused whole. Preflight downstream obligations before advancing musical state. A strict 48-event destination fails admission. For a buffered send with one block of allowed slip and guaranteed empty next block, retain the group upstream and send all 16 next block. Never postpone accepted live releases behind newer attacks. Without capacity to retain or drain, report loss and enter the header's recovery path.

Use one writer in prepared order and one complete publication per handoff. Producer and consumer on different cores follow D01 ready and return ordering. For two unrestricted sources budget up to 94 visits before expansion, so one strict merged output needs a tighter proof. Three-way harmony can demand 141 outputs from 47 attacks. Budget generated releases too. A delayed path reserves its future window within D01 retention or uses a bounded queue. No scanning beyond the future edge. A scheduled track retains offsets with counts through rotation. A past edit alone sends nothing.

## Serial and detach

Two independent 64-byte arrays, quota eight bytes per direction per service. At RX totals produced=65 and consumed=63, read I and LF at indices 63 and 0, then retire two. Queue OK plus LF at TX total zero. If only O is accepted, retire one and keep K and LF. At 64 outstanding bytes the producer stops. The command owner handles incomplete lines, bounded overflow discard through LF and retry on later service. No line convention for binary streams.

Detach generation 7 after O. Invalidate the reply and any partial input. Quiesce before resetting totals. Generation 8 on the same logical port cannot consume the old suffix. Independent MIDI functions remain live. For a lost keyboard with a surviving dedicated route and 128 held keys, reserve sustain-off then ascending releases. At 47 per empty window the drain is 47 + 47 + 35 in three services, subject to sink bandwidth. Suppress new attacks until safe. A disconnected destination cannot acknowledge silence. Preserve unrelated keyboards through separate paths. A deliberate Patchbay cable cut does not synthesize a route back to the old instrument.

## Scope and checks

Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3 share source semantics. MCU per-block code, state, queues accessed by PB and working windows stay in internal SRAM. No parser, transport, allocator, firmware, voice algorithm, long-message protocol or physical timing qualification. Replay vectors in analysis before release.

Debian GCC 12.2.0 passed `c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp`. Host layout and illustrative constants only. Consumer declarations are unlinked.
