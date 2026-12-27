# D03 · Evidence and design choices · 2026-12-27

**Requirements.** Primary a7680205804306a544991f6e5192fd7247b7c082, firmware/architecture 01–08 (especially 03 and 08, consolidation 3a51b721), inventory 01–07, docs/one-minimidi.md, campaign D03 and V02. Approved D01 52edc411c59def4a91b763007897953d77e2560d and D02 1a80c02b69613bf41a805a4de5fdd9778e3bf30b verified through both review chains. Their lifetime, delivery, failure and timing rules remain in force. No reopening of either contract.

Historical observations below refer to primary source history and Firmware R204–284 bundles, snapshot b24cc980418aaf04cda4b92ff6c2e797a6c0dfd2. Round IDs identify the corresponding bundle's REVISION and SHA256SUMS. Source, report and trace review only. No provider reruns. Internal v2 and R249 carry MIT notices. No code imported from experiments or external sources.

## Evidence matrix

| Use and units | Observation and limits | Proposal and alternative |
|---|---|---|
| Lifecycle E01–02 E09 T02 | v1 0554c951f9e52ea1ed30e5dffdb40c7ba37192d5 src/module.h virtual Init/Tick/Test and Lua commands, mod_Synth.cpp preset initialization and note forwarding. R204 include/fw.h PB/RR receive different arguments and return test observations. R214 evidence covers 8 jobs, sparse RR and concurrent refusal. | Retain explicit setup, separate prepared role symbols and one owner. Remove virtual dispatch requirement, per-call frame count and harness result words. RR continuation stays in context. |
| Native binding P08 E08 T02 | R208 numeric208.h stateless primitives. R213 5da3a0b6 r213/voice.hpp and voice.cpp use 140-byte state including PCM, but mutable global step213 and blocks213. golden.txt exercises output, evidence rejects altered text, machine and relocation. R234 two placements and both binding modes, R236 loader and R255 pending selection. | Sharing code requires moving mutable globals into owned state or explicit shared resources. Keep fixed addresses eligible for direct linking, mutable ports resolved once. Never infer relocation freedom from a context argument. |
| Allocation P08 P13 L05 | R229 e871644d synth.h and test.c use six voices, four events, FIFO including steals, pending count guards and pedal. R249 87193225 rack.h, rack.c, take.c, test.c and replay.txt exercise six shared slots, two providers, activation failure and saturation. 144000 samples and 4500 block records agree. M33 rack text 780 B, FM 316 B, rack context 332 B plus 60 B per FM layer in that build. | Share kernel, private contexts. Preserve repeated identities and tails. Rack chooses fixed, shared or reserved plus pooled slots. Reject unbounded outstanding notes. No fixed layer count or transport event limit derived from the rack. |
| FM, additive, drums P09 P10 P12 | R245 107f1eb6 fm.h and replay.txt four voices and 4500 matching envelope/phase/voice rows. R246 additive.h bounded partials. R248 kit.h and README choke lanes, seeded hits and ignored Off for this kit. | Cost operators, partials and hit lanes separately. No mandatory note-off interpretation for every instrument. A single gate value would lose same-frame transitions. |
| Sample playback P11 P17 P24 | R230 pcm.h finite resampling and source extent. R247 5fd7de27 bank.c/test.c readiness, 32 allocations with 26 steals in stress case, replay.txt 192000 samples and 6000 records. R269 held cursor under misses. | Bound interpolation, layer expansion and readiness independently. Preload or stage, never wait inside PB. Reject arbitrary jumps without accessible spans. No universal 19-turn prefetch. |
| Signal chain P03–04 P14–16 | R226 mix.h, R227 mod.h, R250 delay.h and replay.txt 9000 phase/head/base records, R251 level.h with modulation, R265 room.h and replay.txt 18000 blocks with retained tail. | Typed lanes, stable scalar or audio-rate control, private persistent history. D01 replaces R207 leases. Recycle a track separately from resetting an effect. Charge nested R230/R250 and math helpers once. |
| Non-audio and MIDI P01–02 P05–07 P22 | R225 transform.c refuses coupled overflow, R228 transport.h due checks, R233 cv.h offsets, R242 release reservation, R243 mixed cues and R244 history. R223 binding snapshot. | D02 ordered windows also for empty input. Preserve offsets and whole-group refusal. Trigger clock/gates before affected samples. Keep cue, history and musical clock types private. |
| Analysis and capture P18 P21 | R231 meter.h and evidence interleave PB and frozen analysis. R232 tape.h and evidence cover dropout, undo and retry. | RR reads pinned storage. Separate caller-paid synchronous work from independent turns. No pretending every step runs next block. |
| VM and mixed P19 P20 | R266 25a05e05 vm.h, replay.txt five rows, 48000 samples and three rejection codes. Its count enumeration is fixture-specific. R267 7f0dee29 mixed.c assumes 136-byte context and rejects more than one event. Native/WASM replay agrees across 6000 blocks. | Keep one native envelope for qualified bounded interpreter or mixed entry. Reprove paths for actual D02 workload, remove one-message convention. Disable failing instance without rolling back observed writes. |
| Scheduling E02 T03 T05 | R252 disassembly audit rejects recursion and unknown indirect targets, M33 hook discrepancy and unvisited branches. R270 synthetic pass only. R271 bench.S and report show linked Pulse raw maxima 1536 M33 and 2710 M0+ cycles in masked 64-pass runs. R275 outstanding IRQ, R284 corrected mixed normal end max 10250 vs PB 2945 cycles. Failed pilot excluded. | Reserve inclusive job and service costs separately. No transfer of fixture timings to this API. Require conservative evidence per linked target. |
| Deployment E05–06 E09 T04 | R237 timed remote delivery, R280 reduced physical lane, R282 slice.c and evidence 95 edit boundaries and overrun PCM, R283 independent worker emulation. R277 host held and R279 concurrent storage unqualified. | Bind pointers locally, transport selected data only. Preserve digital replay. No implied remote pointer, host device or storage guarantee. |

## Earlier evidence and conflicts

DSP-VM docs/adr 0010, 0013, 0015, 0022, 0026–28 and src/rack.cpp (history 83099f30, d90c98c5, 584c62cb) distinguish ordered hooks, full-window interpretation, fault containment and instrument-owned allocation. A whole chord may drive a single decision. Keep private register banks for complex layered patches. Standard allocator optional. R249's oldest attack among releasing slots need not be earliest release onset. Use the ADR default in the example policy, declare alternatives explicitly. Do not equate silence with completion. A steal must sever ownership before reusing a slot. Clean state before new assignment. An identity can be represented by a bounded outstanding FIFO position, with pedal and scoped recovery tracked by the owner.

Architecture 08 cites R16 placement matrix (eight voices 614 µs SRAM/SRAM versus 982 µs SRAM/flash under competing traffic), R35 FM2 native 1942 versus VM 8185 instructions in one attack, and R159 functional comparisons. R17 section restrictions and R35/R36 pool experiments inform audit and relocation only. Neither old page sizes nor measured ratios set this ABI. R261 Lua belongs to separate RR policy, never a generic suspension mechanism.

## Why this boundary

One function type, one argument, one result word, zero universal context fields. Same C declaration for PB, RR and optional stopped hooks, role resolved by symbol at preparation. Distinct layouts are typed package data, checked by one generic field/extent and binding validation pass. A universal clock plus port-array argument would simplify some adapters but add unused fields and runtime lookup for fixed jobs. Context-only requires explicit binding writes for moving views. Charge them once per job. Direct references can omit invariant loads. A job list needs two pointers per scheduled entry when stored as function/context pairs (8 bytes on conventional 32-bit Arm), plus scheduling metadata. No compulsory table if statically called.

A typed private action span is an instrument detail. For sample-accurate actions, process all transitions at offset k before rendering k. Prepare slices by bounded assignment, including steals and fanout, or consume directly inside the manager. Do not rescan 47 events in every voice by default. Admit actual worst-case action generation, pending-note storage, compaction, tail and reset costs. On refusal retain input under D02 or trigger its loss rules. Once writes become observable a fatal result cannot undo them. D01 staging is required where old data must survive failure. A stopped stop-hook failure keeps resources isolated for recovery. No live retry loop.

### Profile declaration and admission

For each selected symbol pin target ISA, endian, calling and float conventions, pointer width, runtime and layout versions, binding model, compiler/flags, linked hash and permitted callees. Specify context and port offsets, alignment, data extents and access, initialization image, resource lifetimes, scratch, nested stack, active path limits from README, core, clock/rate, release, deadline, lead and service gap. Measure final paths and record evidence class. Reject unknown layout, CPU mismatch, unresolved helpers, unbounded indirect calls, recursion, blocking, unavailable working set or unproved strict deadlines. Include clear, fallback, fault, cleanup, publication, DMA and peer interference. On each core sum inclusive PB bounds plus largest admitted RR step, mandatory service, IRQ, scheduling and margin within 32/rate seconds, checking individual earlier deadlines too. Do not double-count nested providers. At 150 MHz and 48 kHz the whole interval gives 100000 cycles. No example has a certified budget.

## External comparison

Consulted 2026-12-27. Concepts only, no source text or implementation borrowed.

* [Arm AAPCS32 2025Q1](https://raw.githubusercontent.com/ARM-software/abi-aa/2025Q1/aapcs32/aapcs32.rst) describes argument and return registers. One pointer and one word result fit the base convention. This proves neither call latency nor compatibility across ISA or float conventions.
* [LV2 Core](https://lv2plug.in/ns/lv2core) separates instance connections, activation, run and cleanup and documents hard-real-time restrictions. Keep prepared typed connections. Omit dynamic discovery and variable sample counts.
* [CLAP 1.2.2 plugin.h](https://raw.githubusercontent.com/free-audio/clap/1.2.2/include/clap/plugin.h) defines activation with sample rate and frame ranges and explicit processing lifecycle. Resolve rate offline and use fixed intervals. No desktop host callback object or plugin compatibility implied.

## Checks and gaps

GCC 12.2.0 host and Arm GNU 12.2.1 syntax checks passed with C++17, Wall, Wextra, Werror, fsyntax-only. Arm used -mthumb with -mcpu=cortex-m0plus and -mcpu=cortex-m33. D01 and D02 sibling headers pinned above. No linking, execution or cycle measurement. V02 should compare identical actions, late Off, FIFO repeats, pedal, tail completion, steals, order and PCM for one, three and larger admitted counts. Compare code/table duplication, per-instance bytes, binding, assignment, dispatch, helpers and linked instruction counts on Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3. Include coupled refusal, stale bindings and RR deferral. No physical qualification.

## Inventory crosswalk

Inventory 07 supplies the complete unit and capability set. Roles below mark direct use or the boundary that keeps auxiliary work separate.

| Unit | Coverage | Processing responsibility |
|---|---|---|
| P01 · MIDI transforms and event routing | M14, M15, M16, M17, M18 | Whole-window transform and coupled refusal |
| P02 · Timed MIDI generators | M19, M35, M36 | Bounded pending and due actions |
| P03 · Audio mixer and conditioning | M20, M22, M23 | Ordered lane reduction |
| P04 · Modulation processors | M24, M25, M26 | Block parameters and sample modulation |
| P05 · Musical transport and sync | M28, M29 | Non-audio clock PB |
| P06 · Sequencer and automation player | M30, M34, M37 | Project prepared cues and notes |
| P07 · MIDI history and record tap | M33 | Capture before retirement |
| P08 · Reference synth and voice primitives | M50, M53, M54, M55 | Shared mono kernel and private state |
| P09 · FM and phase-modulation synth | M51 | Operator feedback state |
| P10 · Additive, harmonic and formant synth | M52 | Bounded partial loops |
| P11 · Sample and GM playback | M56, M58 | Ready sample spans and cursor |
| P12 · Drum instrument and kits | M57 | Choke and seeded hit state |
| P13 · Instrument rack and layered voice engine | M49, M59 | Allocation, layers, tail budgets |
| P14 · Delay and modulated delay effects | M60, M62 | Moving taps and retained state |
| P15 · Reverb and spatial return | M61 | Persistent return tails |
| P16 · Amplitude, nonlinear and dynamics effects | M63, M64 | Gain and dynamics state |
| P17 · Resample and PCM conversion | M65 | Bounded conversion and interpolation |
| P18 · Audio analysis and test signals | M66 | PB meter and RR frozen analysis |
| P19 · Legacy DSP-VM and interpreted MSP | M68, M69 | Only qualified bounded interpreter |
| P20 · Mixed-I/O native reference and extension SDK | M70 | Mixed typed ports, one entry |
| P21 · Audio capture and tape runtime | M78, M79 | Record and playback cursors |
| P22 · MIDI–CV/Gate mapping | M84 | Timed gate and trigger lanes |
| P23 · Network and MIDI Room coordinator | M90 | RR coordinator, no network wait |
| P24 · Stream and prefetch manager | M77 | Prefetch turns or mandatory service |
| I01 · APC Key 25 surface | M39 | RR action and feedback, scheduled musical path |
| I02 · P85 Wrap and generic piano surface | M40 | Scoped release and pedal ownership |
| I03 · Local panel and gesture surface | M41 | Gesture RR |
| I04 · Key Lights and pixel/LED feedback | M42, M47 | Bounded feedback rendering |
| I05 · HID/XY modulation surface | M43 | RR input or admitted modulation PB |
| I06 · Web/desktop/mobile session surface | M44 | Session projection RR |
| I07 · LCD HAT surface | M45 | Render steps and transfer grants |
| I08 · OLED and text/status renderer | M46 | Text updates RR |
| I09 · Control Learn and gesture macros | M48 | Gesture learning RR or caller cost |
| I10 · Library browser and mMedia surface | M83 | Audition selection outside PB |
| I11 · Lua runtime and programmable console | M72 | Separate qualified interpreter turns |
| L01 · Patchbay and graph-control library | M13, M21 | Prepare routing views, caller cost |
| L02 · Shared values and parameter library | M27 | Stable parameters and control calls |
| L03 · Session and applied-state library | M38 | Applied actions outside kernel |
| L04 · Sequencer manager and MIDI editing library | M31, M32 | Offline edits or bounded preparation |
| L05 · Asset, program and instrument library | M71, M74 | Pin instruments and tables |
| L06 · VFS and object-store library | M73 | Async storage boundary |
| L07 · Media import and file codecs | M75, M76 | Decode outside PB |
| L08 · Project persistence, take management and recall | M80, M82 | Quiescent recall and persistence |
| E01 · Bootstrap and recovery | M01 | Boot outside performance |
| E02 · Core runtime / kernel | M02, M03, M04, M05, M06 | Schedule and own instances |
| E03 · Early UI / BIOS | M07 | Stopped setup only |
| E04 · Device and stack registry | M09 | Endpoint availability and lifetime |
| E05 · Stack and compute deployment | M10 | Worker deployment outside PB |
| E06 · TDM and remote buffer exchange | M11 | Timed exchange and service deadlines |
| E07 · Diagnostics and minimal console | M12 | Bounded fault reporting |
| E08 · Numerical and native primitives | M67 | Inclusive numeric helpers |
| E09 · Performance and prepared-image manager | M08, M81 | Activation, drain and stop |
| T01 · Configuration compiler and authoring | M85 | Declare port types and workload |
| T02 · Native compiler, packer and offline linker | M86 | Bind symbols and check layouts |
| T03 · Resource and timing planner / deployment builder | M87 | Admit image, state and timing |
| T04 · Workbench, editor and simulator | M88 | Replay jobs and edits |
| T05 · Test, probe and conformance tools | M89 | Measure exact paths and failures |
