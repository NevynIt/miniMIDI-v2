# D01 evidence and decisions · 2026-12-27

Root draft, no accepted dependencies. Requirements from the campaign PLAN D01 and V01, firmware/architecture 01–08 (especially 02 and 08), firmware/inventory 01–07 and docs/one-minimidi.md. Primary tree a7680205804306a544991f6e5192fd7247b7c082, architecture consolidation 3a51b7210ce367162545fa09c0f0e715133535c8 after HAL refinement e67adad3. Report snapshot b24cc980418aaf04cda4b92ff6c2e797a6c0dfd2. Round IDs below refer to the matching Firmware bundles, their REVISION and checksums. Historical evidence only. No pilot or binary reused.

## Evidence matrix

| Use and units | Observation and limit | Requirement → proposal and alternative |
|---|---|---|
| Time, E02 P05 P06 T05 | R204 cases.h and golden.csv exercise 31→32, R206 clock.c and golden.csv cross 2³² and reject exhaustion, with epoch 9007199254740993 in the trace | Snapshot exact integer epoch and frame, including across WASM (avoid JS Number truncation). Derive t once. Wall time and tempo cannot identify a window. |
| Editable taps, P03 P14–18 P21 L01 | R207 memory.c, trace.c and golden.csv slot 1 holds 12000 at 6–9, −6000 at 10–13, zero at 14. R230 source wrap, R231 frozen analysis and R232 stereo capture need different heads. R250 crossfade wraps exercise private effect state. | Keep direct taps and independent positions. Use separate frozen storage when analysis outlives retention. Ping-pong loses history and prepared future. Private delay state need not rotate on Engine ticks. |
| Branch and merge, P01 P03 P13 L01 L02 | R223 binding.c boundary/open and three-pass golden replay separate snapshot from route request. R226 writes through output views. R249 take.c shares code with separate contexts. R282 evidence covers 95 edit boundaries and overrun PCM. | One coherent binding per job, publish route group at boundary. Disconnect before routing suppresses future routing, already deposited data stays. Explicit ordered mix or separate destinations, no automatic branch copies. |
| Event order, P01–02 P06–07 P22–23 I01–02 L04 | R209 streams, R225 chord, R242–244 generation/play/history, R262 edits and R268 packet lab have different bounds. R237 link.c limits one encoding to four messages. | Store ordered counted windows, reset logical count. Record history separately if longer. D02 owns encoding and overflow. No universal four-event cap or per-message endpoint clock. |
| Synth and mixed programs, P08–13 P19–20 E08 | R208 arithmetic, R213 Pulse, R229/245–249 voices, R252 work bounds, R266–267 interpreted and mixed paths. R271 linked measurements cover a specific path. | Bind shared immutable tables once, separate writable contexts and scratch. Stage random access working set in full if needed. No per-voice table replication or implicit PSRAM fallback. |
| Control and displays, I01–11 L02–03 E03–04 | R210–211 normalized controls and pixel transfer, R220–224 and R239–240 feedback, R256–261 surfaces and Lua. R235 input held. | Static latest values or complete versioned banks, audio-rate tracks for modulation. Freeze submitted pixel range or double buffer only if overlap needed. No inference of input availability or pointer retention across suspension. |
| Storage, P11 P21 P24 I10 L05–08 | R215 cancellation and stale active tests, R238 storage, R264 stale collection, R269 stream269.c and check.c hold cursor through four misses. R279 simultaneous physical read/write held. | Async contiguous ranges with separate completion. Size lead for drain and service gaps, never assume 19 turns or per-cell polls. Reject unbounded strict dependency or preload. D07 owns underrun policy. |
| Audio HAL and E06 | R219 audio.c lead and synthetic lane miss across wrap. R237 receive rejects late copies. R278 service.c/replay.c and evidence show two 32768-frame digital takes with leads 1 and 2. R280 windows.c removes FIFO lead and replays 64 windows locally, reduced wire only. | Completed RX and sufficiently early TX per lane. Replicate by interval into local memory, same effective frame for local and remote banks. Fixed +1 and service-time labels both fail. No general wire capacity claim. |
| Contention, E02 E07 T03 T05 | R214 fixed job fixture, R270 planner, R275 load.c and evidence (160 IRQ outstanding, zero misses), R284 schedule.c and mixed trace (normal PB max 2945 cycles, end max 10250, forced end 60099). R284 failed pilot excluded. R276 device composite excludes audio, R277 host held. | Include completion and interference separately. Preserve other admitted PB jobs on returning overrun, defer affected RR, isolate unsafe ranges. Neither PB return nor an IRQ deadline proves retirement. |
| Deployment, E01 E04–05 E09 T01–05 | R234/236 offline bind/load, R253–255 plans, R273 recall, R274 workbench, R281 SRAM start, R283 separate worker emulation | Named references and per-image address resolution. Drain before rebind or retain old storage until retirement. No persisted pointers, shared physical addresses or assumed common ABI. |

## Earlier evidence and conflicts

v1 miniMIDI 0554c951f9e52ea1ed30e5dffdb40c7ba37192d5 src/mod_DSP.h lines 14–26 masks relative slots from microseconds. src/mod_USB_Audio.cpp lines 34–118 and 273–285 separate cursor and packing from playback. Keep relative access and packing visibility, replace time sampling with the shared frame snapshot. In v2 see labs/audio-buffers/docs/adr 0002–0008 and 0011–0013, src/music.hpp advance/read and engine.hpp prepare. R02 two wire slots are independent of memory depth. DSP-VM ADRs 0010, 0017–18 and 0028 distinguish order, track permissions and device-local data. Its src/rack.cpp lines 283–285 clear transient streams, destructive for prepared tracks. Patchbay ADR 0002 and USB device capture queue (labs/usb-descriptors/src/audio.hpp) explain why a cable change and a packed sample have different cutoffs.

## Cost and admission

R207 memory.h exposes five structs (3+5+2+2 fields plus PCM array), ten functions including setup. memory.c takes a whole-track gate even for disjoint cells. evidence.txt lists unresolved atomic compare-exchange and fetch-sub on M0+. Proposed D01 exposes zero structs and one constexpr expression. Required plan facts remain base, type/extent, N and F for tracks, access schedule and placement. Derive mask and history. No stored cursor per reader unless it moves independently. No per-track clock duplication required. A raw pointer plus dynamic mask costs two words on a 32-bit target if both are stored. Expected local index cost is one add and mask plus addressing per contiguous run, no mandatory atomics, calls or copies. One 64-byte mono reset per ordinary advance. These are source estimates. V01 must measure linked code and helpers.

Check offset plus rounded extent without overflow, reserve padding and nonoverlapping physical banks once including stacks, code and queues. Establish real typed object lifetimes, no byte-array type punning. Use at least 32-bit unit offsets for 8 MiB (131072 units). Static flash assets immutable, extended memory for qualified non-PB use, native pool separately budgeted. Reject impossible placement. For crossing contexts budget availability before first read and retirement before next conflicting access including aliases and cache lines. A scheduled single owner with synchronized phase transitions can amortize handoffs over many cells. Independent readers need all completions. A shared mutable counter alone cannot publish coherent contents. Never assume a 64-bit atomic clock read on a 32-bit core. Use the Engine snapshot. No new mandatory runtime metadata.

## External comparison

Consulted 2026-12-27. Concepts only, no code or text imported. Internal v2 and R207 carry MIT notices. No external licensing dependency.

* [C++ working draft, intro.races](https://eel.is/c++draft/intro.races) grounds conflict and happens-before rules. Use ordered CPU publication and retirement. The evolving draft is neither device coherence guidance nor a target compiler audit.
* [Linux circular buffers](https://docs.kernel.org/core-api/circular-buffers.html) illustrates power-of-two indexing and producer/consumer barriers. Its head/tail queue reserves space to distinguish full from empty. All N miniMIDI labels remain usable because readers do not dequeue.
* [Linux DMA mapping guide](https://docs.kernel.org/core-api/dma-api-howto.html) separates CPU/device addressing, synchronization and reuse. Keep direction and lifetime discipline, leave mapping and barriers to each HAL. Linux APIs supply no Pico timing evidence.
* PortAudio v19 generated ring documentation was inaccessible through the research tool. No conclusions drawn from it.

## Inventory cross-check

All development units and capability IDs from inventory/07. Right column gives proposed D01 responsibility or boundary. Evidence groups above share one binding model across the five HAL families.

| Unit | Coverage | Memory use or boundary |
|---|---|---|
| P01 · MIDI transforms and event routing | M14, M15, M16, M17, M18 | Ordered transform inputs and distinct merge destinations |
| P02 · Timed MIDI generators | M19, M35, M36 | Future note windows with private pending state |
| P03 · Audio mixer and conditioning | M20, M22, M23 | Ordered PCM overwrite and mix |
| P04 · Modulation processors | M24, M25, M26 | Scalar versus audio-rate modulation |
| P05 · Musical transport and sync | M28, M29 | Stable frame anchor independent of musical seek |
| P06 · Sequencer and automation player | M30, M34, M37 | Ready score slices and future events |
| P07 · MIDI history and record tap | M33 | Capture before overwrite, retain history |
| P08 · Reference synth and voice primitives | M50, M53, M54, M55 | Shared oscillator tables, private voices |
| P09 · FM and phase-modulation synth | M51 | Phase state and SRAM lookup |
| P10 · Additive, harmonic and formant synth | M52 | Bounded partial scratch and output |
| P11 · Sample and GM playback | M56, M58 | Ready sample spans and loop heads |
| P12 · Drum instrument and kits | M57 | Shared kit samples and retrigger state |
| P13 · Instrument rack and layered voice engine | M49, M59 | Layer contexts and explicit sum |
| P14 · Delay and modulated delay effects | M60, M62 | Moving fractional delay taps across wrap |
| P15 · Reverb and spatial return | M61 | Independent feedback tails and return |
| P16 · Amplitude, nonlinear and dynamics effects | M63, M64 | Sidechain reads before destructive processing |
| P17 · Resample and PCM conversion | M65 | Separate source phase and destination span |
| P18 · Audio analysis and test signals | M66 | Frozen analysis range or retained copy |
| P19 · Legacy DSP-VM and interpreted MSP | M68, M69 | Restrict interpreted access to bound views |
| P20 · Mixed-I/O native reference and extension SDK | M70 | Mixed typed inputs and private scratch |
| P21 · Audio capture and tape runtime | M78, M79 | Concurrent record and playback positions |
| P22 · MIDI–CV/Gate mapping | M84 | Gate and control windows |
| P23 · Network and MIDI Room coordinator | M90 | Packet staging before ordered delivery |
| P24 · Stream and prefetch manager | M77 | Batch fill and drain ranges |
| I01 · APC Key 25 surface | M39 | Ordered controls and LED feedback |
| I02 · P85 Wrap and generic piano surface | M40 | Independent piano input and output |
| I03 · Local panel and gesture surface | M41 | Debounce state and intent queue |
| I04 · Key Lights and pixel/LED feedback | M42, M47 | Pin submitted LED bytes |
| I05 · HID/XY modulation surface | M43 | Publish XY together |
| I06 · Web/desktop/mobile session surface | M44 | Applied state snapshot for remote session |
| I07 · LCD HAT surface | M45 | Stable RGB565 transfer region |
| I08 · OLED and text/status renderer | M46 | Monochrome surface lifetime |
| I09 · Control Learn and gesture macros | M48 | Learn state and gesture events |
| I10 · Library browser and mMedia surface | M83 | Pin audition asset generation |
| I11 · Lua runtime and programmable console | M72 | No transient PB pointer across yield |
| L01 · Patchbay and graph-control library | M13, M21 | Coherent binding group and explicit routing |
| L02 · Shared values and parameter library | M27 | Version multiword values |
| L03 · Session and applied-state library | M38 | Ordered actions and published state |
| L04 · Sequencer manager and MIDI editing library | M31, M32 | Separate editable score and ready windows |
| L05 · Asset, program and instrument library | M71, M74 | Immutable selected assets |
| L06 · VFS and object-store library | M73 | Pin request payload until retirement |
| L07 · Media import and file codecs | M75, M76 | Offline conversion scratch |
| L08 · Project persistence, take management and recall | M80, M82 | Serialize identities and pin take data |
| E01 · Bootstrap and recovery | M01 | Reserve bootstrap memory outside performance |
| E02 · Core runtime / kernel | M02, M03, M04, M05, M06 | Own timeline, placement and recycle |
| E03 · Early UI / BIOS | M07 | Startup display scratch |
| E04 · Device and stack registry | M09 | Publish endpoint availability |
| E05 · Stack and compute deployment | M10 | Separate node address spaces |
| E06 · TDM and remote buffer exchange | M11 | Validate interval before remote placement |
| E07 · Diagnostics and minimal console | M12 | Bounded diagnostic snapshot queue |
| E08 · Numerical and native primitives | M67 | Caller-provided spans, no owned ring |
| E09 · Performance and prepared-image manager | M08, M81 | Drain old image before reuse |
| T01 · Configuration compiler and authoring | M85 | Describe logical references |
| T02 · Native compiler, packer and offline linker | M86 | Resolve aligned pointers per target |
| T03 · Resource and timing planner / deployment builder | M87 | Check extent, lifetime, contention and lead |
| T04 · Workbench, editor and simulator | M88 | Simulate same labels and retirement |
| T05 · Test, probe and conformance tools | M89 | Replay aliases, misses and stale deliveries |
