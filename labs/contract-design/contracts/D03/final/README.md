# D03 · Processing ABI, instances and voices · approved

[Header](contract.hpp) · [Examples](examples.cpp) · [Evidence and alternatives](../v1/analysis.md)

One C-callable function type serves separate named entries. The prepared job supplies the right function and instance address. Its package specifies the exact typed context. A mixer never sees a dummy MIDI list. A MIDI filter never pays for a silent PCM output. Workload declarations live in the prepared plan, outside the call.

Dependencies are [D01](../../D01/final/contract.hpp) at 52edc411c59def4a91b763007897953d77e2560d and [D02](../../D02/final/contract.hpp) at 1a80c02b69613bf41a805a4de5fdd9778e3bf30b. No change to either. No DSP, allocator, loader, scheduler, callable service ABI or hardware implementation.

[Review decisions](DECISIONS.md)

## Run one block

```text
Stopped    allocate → bind typed resources → init
Owner PB   snapshot → translate once → render A, B, C → mix → publish
Owner RR   if admitted, advance one step on a pinned older snapshot
Stopped    close → drain → stop → release
```

The example profile uses a 48 kHz clock, Core 1 musical PB and Core 0 HAL. Each 32-frame interval is 666⅔ µs. Bind the coherent clock and route revision at entry only where needed. A pointer to a current window must be refreshed before the next use. Pinned tables and private state survive calls. No mutable instance spans concurrent jobs. Cold start from explicit defaults, including empty assignment state. Transport Stop, pedal release and Panic are musical operations distinct from unloading a package.

Before scheduling, pair the symbol with its target-specific context declaration. Validate every field offset, type, privilege, alignment and extent against the selected package. Reject a wrong layout even if byte sizes match. Use the same entry type for direct calls and tables of prepared jobs. The C declaration corresponding to the example voice is `uint32_t voice_pb(void *instance);`. C++ exports use C linkage and noexcept. No C++ object model is exchanged. A direct-linked table can omit the context pointer field for that table only in a separately matched layout.

## One voice or three

In examples.cpp, initialize a writable copy of the first prepared Voice, call prepare once while stopped, then standalone on each block and after_drain once on retirement. In this example each attack list applies once. Replace it with zero count for an empty next block. Phase, pitch step, level and filter persist. An empty action list can still render a tail. Reuse an inactive slot only after explicit completion or an intentional steal.

For a C major chord use the three prepared contexts with separate output lanes. The initial action vectors illustrate the assignment owner's output. Bind transient action slices each block. For explicit dispatch the owner first translates the D02 input, then the scheduler calls voice_pb three times directly in order with the respective context addresses. For batch dispatch the manager owns the same three initialized contexts and does translation and rendering inside one entry. Use exactly one owner for nested initialization and teardown. Keep reduction order and saturation identical.

| Cost per example block | Standalone | Three explicit | Three batched |
|---|---:|---:|---:|
| Scheduled voice or rack entries | 1 | 3 | 1 |
| Active kernel evaluations | 1 | 3 | 3 |
| Voice frames | 32 | 96 | 96 |
| Voice context bytes on checked Arm profiles | 28 | 84 | 84 |
| Output bytes before mix | 64 | 192 | 192 |
| Shared waveform bytes | 512 | 512 | 512 |

One copy of code per compatible linked kernel. The 12-byte mutable State is inside each 28-byte context. The other 16 bytes are table, actions, count and output bindings. The 84-byte array is payload before placement padding. If reserved together in D01 units it takes 128 bytes. Three four-byte initial actions cost 12 bytes before rounding. Manager adds input and offsets pointers, 128 pending counters and six words of assignment state (160 additional bytes on 32-bit Arm, 244 total rounding to 256 when reserved alone). The same allocation bookkeeping is needed outside the explicit jobs for equivalent pooled behavior. Include action scratch, mixing, stack and scheduler storage separately.

Let D be measured outer dispatch overhead, K one render excluding call overhead, A the assignment pass and M mixing. For three active voices, compare A + 3(D + K) + M with D + A + 3(K + inner call overhead) + M. Charge an additional outer dispatch if the explicit allocator runs as its own job. Inlining can remove inner calls. Batch when one owner controls the pool, individual jobs when fixed independent patches already have separate scheduling needs. Neither implies a universal count or measured speedup.

Include the same mix dispatch in both totals if separately scheduled. Charge each call and result check that survives linking, action pointer/count rebinding, stack depth and saturation helpers. Three stored job pairs cost 24 bytes versus eight on 32-bit Arm. Direct calls need no repeated function table.

## Assignment and commit

The assignment owner reserves capacity for the whole note-only block. With all slots occupied, 47 attacks can each require a cut and onset. Reserve 94 actions in one pool (376 bytes, rounded to 384). Reject 93 for this workload. Each slice can range from zero to 94, with their sum at most 94. Never divide the bound evenly.

In one ordered pass, record up to 94 temporary actions and target bytes and count each target. Compute three starting indices by prefix sum. Scatter stably once using three byte cursors. Partition scratch is 476 bytes including six count/cursor bytes, rounded to 512 alone. No second allocator run. Charge up to 141 candidate checks, separate rank and identity updates across at most three slots per event, and 94 scatter visits. Bind the explicit owner’s pool and scratch as separately reserved resources at preparation. Explicit assignment writes an owned pool pinned through the last consuming render. Batch can keep the same pool in call scratch through nested returns. Rebind empty slices next block. Neither form retains scratch pointers for reuse.

The group owner proves fixed lane and slice extents offline and resolves dynamic refusal before consuming input. In this example simulate assignment on a private copy of 128 pending bytes and six words (152 bytes, 192 rounded alone). Charge copy and successful commit. A full required MIDI send refuses before A renders or any audio changes. Otherwise admitted renders cannot ordinarily refuse. Hold the three private lanes until all succeed and the mix is ready. Both schedules publish once at the join.

If B unexpectedly refuses after A advanced, fault the dependent group, isolate its state, suppress publication and apply D02 recovery. Never replay the input. Preserve unrelated work. If an earlier mix must survive failure, stage a separate 64-byte mono result and budget commit, or prove no failure can follow the first write. Reject unsafe direct paths. Budget the longest executed prefix plus fallback.

## Steal and late release

The five-event trace attacks A (C4) at frame 0, steals for B (D4) at 8, then receives A’s late Off at 12. The owner remembers A was stolen and consumes that release without touching B. At 20, zero-velocity On releases B before C retriggers D4. Both transitions reach the kernel before rendering sample 20. The example uses an immediate cut on steal, which can click. A crossfade requires additional admitted tail work.

For repeated C4 attacks retain FIFO positions including stolen attacks. A late release consumes the old position. Never wrap a live identity into a replacement. Bound outstanding identities separately from active voices and reserve recovery before accepting attacks. Standard preference is free, earliest releasing, oldest held. Fixed slots, shared pools, hybrid reservations, drum choke and custom interpretation belong to the instrument. A silent modulation voice may remain active.

In this single-route profile pending[key] counts unmatched attacks including stolen ones. Reject the group before a 256th outstanding attack on one key. A held identity stores key and one-based FIFO position, with position zero reserved for a tail. Off removes the oldest position, releases only a matching live owner and shifts later matching positions down. Ignore unmatched Off. Use bounded age ranks within held and releasing sets. Never wrap counters. Apply D02 recovery if a refused group cannot be retained.

Freeze ordinary availability at assignment start. In this example step stores a positive 31-bit increment and a high release bit while active. Gate zero starts release. Gate one always resets before onset, even on the same key. Thus the off/on pair at 8 cuts immediately. At 20 normal release runs before the new attack resets it. Without retrigger the tail remains busy until the kernel writes step zero at exact terminal completion. Read successful state at the next block boundary, at most three checks. Empty actions and zero samples do not imply completion. Within a block reuse occupied slots only by explicit steal. Charge up to three live tails and 47 onset resets.

## Example workload declarations

Illustrative fixed maxima per call, independent fixtures. All PB rows execute once per 32 frames. Each MIDI input/output uses one D02 Window unless stated. A smaller traffic bound requires proof upstream. Empty windows are valid. No per-voice MIDI quota.

| Entry | Prepared work and output | Boundary |
|---|---|---|
| Manager PB | One timed window, 47 visits, three slots, at most three candidate checks per event for simple single-layer note assignment, 96 voice frames | For this note-only profile reserve up to 94 four-byte transitions across voices (off plus on per attack). Charge ordering, routing and state checks separately. Additional pedal or layer fanout needs new bounds. |
| Transform PB | 47 ordered visits, transpose in range, at most 47 writes | Preflight the complete group before consuming it. Full destination refuses with no changed mappings. Retain at producer under D02. |
| Mixer PB | Two mono lanes, one stable gain, 64 input reads and 32 output stores | Sum wide and saturate once. Reject unintended output alias. |
| Sampler PB | One D02 input, up to 47 controls and one ready 32-sample mono span at unit rate | If absent use prepared silence and record underrun. No external fetch or cursor advance on miss. |
| Delay PB | 32 reads at block −1 and 32 current output updates with fixed feedback | At t=8 read slot 7 for mask 7. Require retained history and safe write phase. |
| Clock PB | Up to 47 System events, count F8 pulses, no audio | Empty window still completes. Counter is unsigned modulo 2³². |
| Mixed PB | Up to 47 gate events and ordered sends, 32 dry reads and wet writes | Refuse coupled changes before touching audio if MIDI cannot commit. |
| Meter RR | Eight samples from pinned frozen block per eligible turn, four turns total | Advance private index and peak. No borrowed PB pointer or guarantee of four consecutive ticks. |

The meter starts with next=0. Successful eligible turns advance to 8, 16, 24 and 32. Only the transition to 32 publishes the peak once and retires the pin after the last read. A deferred turn changes nothing. Closing after turn two discards the private peak and releases the pin after the active call finishes, without waiting for another turn. Budget cancellation. If retention cannot cover service gaps, freeze a separate 64-byte copy or reject strict reuse. A deadline still requires bounded service gaps.

Return 0 means call complete, including an RR step with more work pending. Return 1 leaves dependent state and input intact. Report the miss and use a separately safe fallback, never stale output. If retention is impossible apply D02 loss handling. Fatal return 2 isolates the failing instance and dependent group. Quarantine incomplete output and preserve granted ranges. No silent retries. A returning overrun still leaves other admitted PB jobs due and defers RR on that core. Nonreturning native code cannot be contained by a return code.

These fixtures lack qualified timing bounds. Strict admission also needs the linked image, stack and scratch limits, reachable helpers, error and cleanup paths, cycle evidence, service, IRQ and bus margins described in [analysis](../v1/analysis.md). Linux/Pi and browser replay use local bindings. RP2040 and RP2350 Arm/Hazard3 need separate target profiles. No physical qualification.

## Circuit Tracks and Circuit Rhythm

Both profiles use the same engine. The sequencer resolves scenes, chain positions and seeded choices. It preserves stable ties and schedules by block and offset. The instrument keeps lanes distinct and applies automation, cuts and attacks before the affected sample. Budget the whole coupled group including any explicit choke partners. The trio’s note-only bound does not cover arbitrary choke or layer expansion.

For the synthetic R200 case at 48 kHz and 120 BPM, lane A hits at frames 0, 3000 and 7000 and repeats 12000 frames later. The same-slot retrigger at 3000 is block 93 offset 24. The flip at 7000 is block 218 offset 24. End the old hit before that sample. A known missing flipped slot still cuts to silence. Unexpected late delivery follows the declared miss policy. A stale release cannot stop a replacement. Lane B holds for 24000 frames and Tracks synth chords stay polyphonic. Keep old sample storage pinned through the last reader even after a cut.

Parse files, convert and resolve assets outside live processing. Preserve original bytes, assets and unknown fields. Preview unsupported, approximated and discarded features before restricted export. Require explicit choice before writing a separate copy. The unrestricted profile stays intact. These are design examples for V08, with no claim of device fidelity.

## Compile checks

Passed with the pinned sibling headers, including the 32-bit Arm layout assertions. These checks do not link the declared example symbols or prove behavior.

```sh
c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp
clang++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp
arm-none-eabi-g++ -mcpu=cortex-m0plus -mthumb -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp
arm-none-eabi-g++ -mcpu=cortex-m33 -mthumb -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp
```
