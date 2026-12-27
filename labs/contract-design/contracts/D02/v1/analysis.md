# D02 · Research and choices · 2026-12-27

**Requirements.** Primary a7680205804306a544991f6e5192fd7247b7c082, firmware/architecture 01–08 (especially 02 and 08), inventory 01–07 (06 supersedes older HAL proposals, 07 supplies the crosswalk), docs/one-minimidi.md and campaign PLAN D02/V03. History e67adad3 → 3a51b721 establishes shared memory family and execution baseline. Accepted D01-final 52edc411c59def4a91b763007897953d77e2560d through both approvals and their refinement chain. Reuse its ownership, recovery and geometry rules unchanged. The layout and policy below are proposals. No prototype timing or capacity becomes an architectural requirement.

## Evidence matrix

Observations from primary history and corresponding Firmware bundles R204–284 (report snapshot b24cc980418aaf04cda4b92ff6c2e797a6c0dfd2). Round identifiers resolve to bundle REVISION and SHA256SUMS. Source and trace inspection, no provider reruns. Internal v2 and R209 carry MIT notices. No external code imported.

| Case and users | Evidence and limitations | Decision and competing approach |
|---|---|---|
| Raw ingress E02 P01 P19 | v1 0554c951f9e52ea1ed30e5dffdb40c7ba37192d5 src/msg_MIDI.cpp copies four bytes, mod_USB_MIDI.cpp is a stub, mod_UART.cpp wires CLI. R204 1ce55d19 include/fw.h and golden.csv use three MIDI bytes and tiny timed fixtures. | Preserve message bytes. Derive length from status. Remove per-event transport time and packet metadata. |
| Multiplex and bytes I01 I02 E07 | R209 d1f718a1 include/mm_comm.h and comm.c reserve/commit use peer acquire and owner release. evidence.txt covers 16 USB packets, CIN errors, CRLF, NUL, busy retry, detach and 100000 windows crossing cursor wrap. Short profile omits System Common. | Keep four-byte records and cable ordering. Endpoint and generation live in binding. Add defined Common. Independent byte rings allow partial writes without mandatory 64-byte frame copies. Coherent host stress cannot qualify DMA. |
| Timing E02 E06 P05 P22 | R206 clock rollover, R228 transport, R233 368ab000 cv.c and README optional offsets and F8 pulses. R237 link.c constrains wire count to four and rejects late copies. R280 reduced lane only. | Side offsets for locally scheduled CV/clock. Preserve target epoch and slot over TDM. Qualify wire capacity separately. Arrival timestamps cannot recover original phase. |
| Graph L01 P01 | R223 evidence.txt tests fan-in, 16 readers and stale timing. R225 aaf3b6d7 transform.c stages release using original assignment, FULL225 on overflow. Two inputs of 16, fanout up to three. | Share const fanout. Merge deterministically. Reserve all coupled outputs before state commit. Charge remembered mappings to transform. No hidden dry path. |
| Generation P02 P06 L04 | R242 aeb6099b timed.c, golden.csv frame 5 and evidence 16 releases, refusal on 17, whole pairs. R243 e9dde3ea player.c and evidence test 32 deliveries, loop/seek and overflow refusal. Cues include non-MIDI actions. R262 golden.csv revisions and R92 replay. | Budget expanded points, loop tail before head and scheduled obligations. Only MIDI projections enter this window. A 32-message score is a design workload, not a claim that every trace has 32 MIDI messages. |
| Recording P07 L07 L08 | R244 ee432bf0 history.h and evidence report FIFO, mixed bars, held state, short history and overflow. R241 import and R273 interrupted take recovery address longer lifetimes. | Record delivered order, local offsets and source before destructive merge. Persist musical positions separately. Retain independent storage beyond D01 history. |
| Surfaces I01–02 I09 L03 | R256 ae4d0a1a apc.c and evidence show 129 releases, stale feedback and cache retry. R257 41f29b75 i02.hpp and replay span 256 layouts, cable 1 keeps C4 at cable 0 loss. R240 actions and R260 learn have separate state. | Track obligations before merge, drain by source on loss. Keep feedback and action acknowledgements distinct. A global All Notes Off for routine detach breaks unrelated paths. |
| Instruments P08–13 P19–20 | R213/229 and R245–249 bounded synths and layers, R266 literal access, R267 mixed I/O, R282 local composition use different subsets. | Translate once at owner, independent contexts and paired note identities for steal/release. No event quota per oscillator. |
| Remote and host P23 T04 T05 | R268 late sequence refusal, R276 evidence 30000 blocks without miss in non-audio composite. R277 host physically held. R283 emulates separate workers. | Preserve ordering at adapters, reject stale sessions. Do not treat lossy packets as reliable bytes or extrapolate composite throughput to MIDI plus PCM. |

## Conflicts and cost

Audio Buffers ADRs 0007/0008 use eight 8-byte events plus separate count, so ten notes span slots. DSP-VM docs/midi.md permits 1–128 records and includes length, time and voice. ADRs 0024/0026/0028 require raw distinctions, mixed programs and local ports. Replace experimental widths and capacities, retain observable order, explicit output and writable history. Patchbay src/engine.cpp lines 41–54 (history 76d3d1df) insertion-sorts and drops at full. Queue before that limit, never after loss. Default to bounded buffering for sequencer sends and merges needing burst absorption. Direct binding suffices when proven. Declare maximum backlog, service gap and delay. Reject sustained excess. Do not silently delay strict events.

Orchestration ADR 0010 resolves raw versus mapped channels. Channel-neutral internal status uses low nibble zero as canonical storage, without implying external channel 1. Retain System routing and channel-preserving Thru. Patchbay ADR 0002 follows current wiring even for Note Off, so a cut can leave sound. R225's remembered release succeeds only through a surviving path. Pair repeated attacks in order where required, retain original output mapping and distinguish stolen voices. If source-specific cleanup is required, do not irreversibly merge indistinguishable owners. Orchestration ADR 0002 distinguishes Stop from Panic. Panic silences locally, requests external silence, flushes queued and future music under D01 retirement rules and suppresses music until explicit Resume. Control remains available. No guarantee an external device obeys.

**Source estimates.** Two public aggregates, six fields, no service entries. Native count costs the same allocation as a byte count. One, two and three units hold 15, 31 and 47 four-byte records including count respectively. A per-cable three-byte scheme saves bytes but loses cross-cable order without extra metadata. Splitting count out of a 32-event payload adds another storage lifetime. Choose three units even for sparse tracks. Eight slots cost 1536 bytes vs 1024 for two-unit slots. Optional offset storage costs 47 bytes per slot, 64 if separately rounded. Use D01 budgeting for aligned arrays and side data. No clearing of unused events. One count reset per recycle. Charge actual visits, queue storage, transformations and copies, never assume all 47 can reach the wire. Simple two-way merge needs at most n+m−1 head comparisons for nonempty inputs and n+m writes. Plan an explicit bound for each additional input and consumer.

For SysEx an adapter would need independent bounded fragment storage, start/end and abort handling, real-time interleave, reassembly limits and detach discard. Unsupported here, including APC RGB requiring SysEx. Reject unsupported input explicitly. Keep palette shorts available. No automatic tunneling into generic CDC or inference of MIDI from UART bytes.

## External comparison

Accessed 2026-12-27. Specification references only, no licensed implementation, images or tables reused.

* [MIDI Association MIDI 1.0 summary](https://midi.org/summary-of-midi-1-0-messages) supports deriving data lengths for channel, Song Position and other short statuses. This overview supplies no planner or overflow rule. F0/F7 framing stays outside the short profile.
* [USB-IF MIDI 1.0, 1999, §5.2](https://www.usb.org/sites/default/files/midi10.pdf) multiplexes cable and code information into event packets. Retain local port order, strip CIN at the adapter. Equal record size does not imply binary compatibility.
* [W3C Web MIDI working draft, 22 December 2026](https://www.w3.org/TR/2026/WD-webmidi-20261222/) uses complete messages for send and disallows running status there. Resolve browser port lifecycle and scheduling at the boundary. Browser time is not the common audio epoch. Draft, no compatibility claim.

## Replay and remaining qualification

V03 should compare R209/225/233/242–244/256–257 projections with the examples on Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3. Include frame 31→32, velocity-zero round trip, short System lengths, malformed count and padding, stable ties, full+release, pressure, Panic, stale 9/17, byte wrap and partial detach. Compare samples/actions or declared faults, no premature reuse. DMA, transport limits, scheduling, physical disconnect and SRAM fit remain unqualified.

## Inventory crosswalk

Each row indicates direct use or the boundary that keeps unrelated code independent.

| Unit | Capabilities | D02 role |
|---|---|---|
| P01 · MIDI transforms and event routing | M14, M15, M16, M17, M18 | Map, split and reserve transformed releases |
| P02 · Timed MIDI generators | M19, M35, M36 | Reserve timed repeats and releases |
| P03 · Audio mixer and conditioning | M20, M22, M23 | PCM only, mapped mix parameters upstream |
| P04 · Modulation processors | M24, M25, M26 | Convert CC into values or automation |
| P05 · Musical transport and sync | M28, M29 | System clock, song position and transport |
| P06 · Sequencer and automation player | M30, M34, M37 | Project score bursts with local offsets |
| P07 · MIDI history and record tap | M33 | Capture port and timing before merge |
| P08 · Reference synth and voice primitives | M50, M53, M54, M55 | Voice actions from ordered prefix |
| P09 · FM and phase-modulation synth | M51 | FM control via instrument owner |
| P10 · Additive, harmonic and formant synth | M52 | Partial controls via instrument owner |
| P11 · Sample and GM playback | M56, M58 | Program and sample note selection |
| P12 · Drum instrument and kits | M57 | Channel 10 boundary and kit triggers |
| P13 · Instrument rack and layered voice engine | M49, M59 | Allocate voices once before layering |
| P14 · Delay and modulated delay effects | M60, M62 | PCM delay, separate from MIDI delay |
| P15 · Reverb and spatial return | M61 | Audio return only |
| P16 · Amplitude, nonlinear and dynamics effects | M63, M64 | Dynamics parameters via mapped controls |
| P17 · Resample and PCM conversion | M65 | PCM conversion only |
| P18 · Audio analysis and test signals | M66 | Meter or test consumer through controls |
| P19 · Legacy DSP-VM and interpreted MSP | M68, M69 | Expose raw bytes, local port and derived length |
| P20 · Mixed-I/O native reference and extension SDK | M70 | Explicit mixed output, no dry duplication |
| P21 · Audio capture and tape runtime | M78, M79 | Transport commands upstream of tape |
| P22 · MIDI–CV/Gate mapping | M84 | Note, gate, trigger and clock order |
| P23 · Network and MIDI Room coordinator | M90 | Network ordering and endpoint loss |
| P24 · Stream and prefetch manager | M77 | Storage ranges only |
| I01 · APC Key 25 surface | M39 | Keybed, panel and feedback paths |
| I02 · P85 Wrap and generic piano surface | M40 | Scoped keyboard and pedal release |
| I03 · Local panel and gesture surface | M41 | Panel actions upstream |
| I04 · Key Lights and pixel/LED feedback | M42, M47 | LED state distinct from MIDI feedback |
| I05 · HID/XY modulation surface | M43 | HID controls upstream of mapping |
| I06 · Web/desktop/mobile session surface | M44 | Expose stable sessions and missing ports |
| I07 · LCD HAT surface | M45 | Display endpoint state only |
| I08 · OLED and text/status renderer | M46 | Render fault counters only |
| I09 · Control Learn and gesture macros | M48 | Learn CC and gesture input |
| I10 · Library browser and mMedia surface | M83 | Audition via routed notes |
| I11 · Lua runtime and programmable console | M72 | Bounded console bytes and explicit emission |
| L01 · Patchbay and graph-control library | M13, M21 | Merge, fanout, route revision and Thru |
| L02 · Shared values and parameter library | M27 | Map CC to values |
| L03 · Session and applied-state library | M38 | Applied actions and feedback |
| L04 · Sequencer manager and MIDI editing library | M31, M32 | Prepare timed score windows |
| L05 · Asset, program and instrument library | M71, M74 | Program selection via mapped events |
| L06 · VFS and object-store library | M73 | Storage protocol separate |
| L07 · Media import and file codecs | M75, M76 | Decode SMF timing before projection |
| L08 · Project persistence, take management and recall | M80, M82 | Persist tracks and logical assignments |
| E01 · Bootstrap and recovery | M01 | Startup console adapter only |
| E02 · Core runtime / kernel | M02, M03, M04, M05, M06 | Clock, publish and retire windows |
| E03 · Early UI / BIOS | M07 | Early console outside musical stream |
| E04 · Device and stack registry | M09 | Stable endpoint and generation |
| E05 · Stack and compute deployment | M10 | Separate deployment transport |
| E06 · TDM and remote buffer exchange | M11 | Transmit target intervals with wire limits |
| E07 · Diagnostics and minimal console | M12 | Bounded diagnostic byte traffic |
| E08 · Numerical and native primitives | M67 | No direct stream dependency |
| E09 · Performance and prepared-image manager | M08, M81 | Drain before activation change |
| T01 · Configuration compiler and authoring | M85 | Declare routes and quotas |
| T02 · Native compiler, packer and offline linker | M86 | Check local ABI and placement |
| T03 · Resource and timing planner / deployment builder | M87 | Admit expansion, memory and service |
| T04 · Workbench, editor and simulator | M88 | Simulate ports and detach |
| T05 · Test, probe and conformance tools | M89 | Golden ordering and fault replay |
