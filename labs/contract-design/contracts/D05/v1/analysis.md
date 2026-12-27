# D05 · Research and choices · 2026-12-27

**Requirements.** Primary e9ee8740, firmware/architecture 01–08 (especially 02, 04 and 08), inventory 01–07, docs/one-minimidi.md and campaign PLAN D05, Circuit and V04–08. The five-family refinement e67adad3 and timing consolidation 3a51b721 govern earlier fixtures. Required D01-final 52edc411c59def4a91b763007897953d77e2560d and D04-final cbd4b3b67ae3bc0db20ff60829594bb924eb77c0 verified recursively through the review graph. Compared pinned D01, D04 and transitive D02 1a80c02b69613bf41a805a4de5fdd9778e3bf30b headers with the local siblings. No new predecessor or architecture change.

## Evidence matrix

Observed results from primary history and corresponding Firmware bundles R204–284 at report snapshot b24cc980418aaf04cda4b92ff6c2e797a6c0dfd2. Round IDs resolve to bundle REVISION and manifests. Historical source, report and trace review only. No provider reruns or code imports. Internal v2 and R215 have MIT notices. Proposals below are unqualified.

| Users and case | Observation and limits | Choice and alternative |
|---|---|---|
| Time and local handoff E02 L01 | R204 fixture, R206 rollover, R207 memory.c track gate, R214 sparse turns and R223 coherent graph. Audio Buffers ADRs 0004–0008, 0011–13 preserve writable history and wire labels. | D01 ordered access locally, synchronized ownership between agents. No whole-track lease, per-cell polling, service-time relabel or shared board pointers. |
| Communication P01 I01–02 E07 | R209 d1f718a1 comm.c and golden.csv validate packet order, busy and independent directions. R256 feedback and 129 releases, R257 scoped detach, R268 stale peer. | Use D02 windows and separate byte rings. Neither R209’s 16 events nor a generic request per event. MIDI lamps use adapter encoding. Unsupported long messages cannot enter the short format. |
| Controls I03 I05 I09 P22 | R210 93ae95b3 control.c, include/control.h and golden.csv carry session, calibrated values, synthetic flags and relative counts. evidence.txt covers 25 release/loss events, stale session and invalid clocks. R220 gestures, R233 timed pulses, R239 HID and R260 learn. | Put units and calibration in prepared channel binding. Preserve contact lifecycle, clipped values and simultaneous edges. Raw diagnostics may stay in HAL. A single latest value loses edges. Do not copy fixture ID limits or debounce policy. |
| Pixels I04 I07 I08 | R211 7480455c pixel.c, test.c and golden.csv exercise six encodings, stride errors and pending replacement. R221 LEDs, R222 OLED, R235 649e4fdf input held, R259 48daae02 evidence matches 40 RGB565 states. | One surface interpretation per prepared binding. Tile when full buffer unaffordable. R211 software cancellation cannot prove DMA retirement. Keep submitted work until D04 terminal collection. No automatic latest-wins across unrelated tiles. |
| Audio P03 P21 E06 | R219 fdc65945 audio.c and golden.csv vary lead and missing lane across wrap. R237 late packet rejection. R278 074febf1 service.c/replay.c reports two 32768-frame digital takes with leads one and two, zero marker mismatches. R280 94c52eb1 windows.c removes FIFO lead and replays 64 reduced windows. | Independent physical and logical timing. Bind completed inputs and sufficiently early TX per path. Group only coupled lanes. No general analog, arbitrary lane or universal +1 claim. |
| Storage L06 P24 | R215 c8a64a4b async215.c/check.c demonstrate 2048-byte span, out-of-order finish and cancellation. R238 e39d6110 storage238.c and golden.csv show 64, 128, 192 staged bytes at frames 32, 64, 96 while ready remains zero. R264 pinned revisions and failed flush, R273 restart prefixes. | One exact loan, direct disposable destination where safe. Distinguish readiness from progress. Failed external writes need progress and certainty before slot reuse. Separate persistent barrier. |
| Streaming P11 P21 P24 | R269 9f814435 stream269.c and golden.csv cover 8640 scenarios. A 16-cell request took 19 granted turns in the model. R279 d5aa8073 archived SD evidence shows 121/184 clean score cases and worst 39112 µs, concurrent physical read/write held. | Demand a real range engine or explicitly paced bounded fallback. No bandwidth inference from turn counts or general 16 KiB watermark. At 48 kHz even 32 mono blocks cannot cover 39 ms. |
| Contention E02 T03 T05 | R275 06699f0b load.c and evidence show 160 IRQ outstanding with zero misses under finite traffic. Stack guard pilot excluded. R271 masked measurements and R284 corrected mixed PB max 2945 vs end 10250 cycles. R270 synthetic only. | Include nesting, IRQ delay, deferred work, DMA occupancy and retirement by first conflict. CPU return cannot prove device completion. No WCET from maxima. |
| USB roles E04 I01 P21 | R276 8155196a main.c and evidence report 30000 PB intervals, zero misses in non-audio composite. R277 371bfd1b host277.c/replay.c offline pass, physical hold. Earlier R112 UAC and R131 hub observations are component evidence. | Pin role, port, topology, class, packet budgets, power and service gaps. No admission of host audio or concurrent storage from device results. |
| Circuit P06 P11–13 L05 | R187–190 preservation, R192 39bc8fc2 selected scene, R197 first forward pattern only, R198–203 audition and archive. R200 548fea90b6 labs/usb-descriptors/r200/README.md uses synthetic same-lane retrigger and missing flip. | Bind both profiles through existing resources. Preserve lane identities, prefetch worst admitted transitions, pin outgoing storage. No profile-specific HAL branch, format parser or device fidelity claim. |

## Earlier evidence and hardware reach

v1 miniMIDI 0554c951f9e52ea1ed30e5dffdb40c7ba37192d5 src/mod_USB_Audio.cpp uses +2 and −1 cursors and stereo packet packing. mod_USB_MIDI.cpp is a stub. mod_UART.cpp wires CLI. mod_SD.cpp discusses competing USB and stdio ownership. Preserve independent cursors and explicit media ownership. Replace wall-time slot assumptions with D01 snapshots. In v2 labs/usb-descriptors/docs/adr 0001–02 place clock locally and separate USB service from rendering. Use those as a starting placement, subject to resource admission. R120 wire work and R162 tile evidence inform R280 and R211 respectively. R235 display evidence cannot authorize input.

Inventory 02 infrastructure coverage by capability ID:

* H01–12 boot, time, IRQ, GPIO, ADC, PWM, buses, UART, PIO/DMA, power and mapped memory determine admission and calibration. H13–22 digital and analog audio, codecs, USB audio, test and TDM adapt to timed local lanes.
* H23–29 USB role, descriptors, MIDI, serial and storage bindings. H30–34 HID transport feeds controls. H35–40 SD, flash, OS/browser, queues and preload use explicit ranges or direct qualified reads.
* H41–44 controls and H45–48 surfaces share prepared channel or geometry facts. H49–50 musical controllers use communications. H51–52 virtual controls and displays follow the same semantics.
* H53–59 DIN, CV/gate, wireless and network adapters preserve protocol boundaries. H60–65 discovery, reset, deployment, SWD, diagnostics and observation are infrastructure. No sixth family.

## Simplicity and cost

One aggregate with five fields, zero mandatory functions, base classes or queues beyond existing contracts. Session, interval and capacity belong to the batch. Event values fit signed 32 bits for calibrated voltage and motion. The second coordinate preserves atomic contact updates. Channel selects prepared meaning. Offset and flags preserve timing, clipping and synthetic release. Three channels can represent independent XYZ axes. Changing calibration requires coherent rebinding. Budget raw report expansion, active state, terminal cleanup and consumer visits. The R210 extreme needs 24 releases plus endpoint loss status. At 12 bytes each plus count that release array takes 292 bytes rounded to 320 before separate status. Smaller plans prove smaller bounds.

Do not force a universal descriptor onto shared audio, MIDI, control batches or direct memory. Storage and pixels share D04 grant and completion rules with typed operations. One displayed tile needs four allocation units versus 1800 for a 240 × 240 RGB565 framebuffer. A complete replacement buffer trades RAM for overlap. A 2 KiB exact transfer uses 32 units, one grant and one terminal collection plus admitted pending observations. Two buffers take 4096 bytes before control state. A 12-byte illustrative ticket and eight-byte result do not specify queue depth or descriptor ABI. Charge copies only for staging, conversion or a required snapshot. Costs are arithmetic, not measured speedups.

The offline profile must prove peripheral and bus compatibility, endpoint sessions, DMA visibility, cache-line isolation, transfer width, chain depth, descriptor lifetime, FIFO slack and interrupt routing. Bound every service step and raw ingress, packet bursts, operations ahead, observation quota, stalled-head delays, queue backpressure and teardown. Use reserved autonomous or mandatory service for deadlines shorter than RR gaps. Reject an unbounded strict path. Cross-core ready and reverse retirement require ordered handoffs. On device error stop future grants and drain any chained accesses and late interrupts before reusing identities. A service can report unknown external effects without exposing dirty RX. OS/browser adapters may stage or complete via asynchronous host events. A simulation must model independent progress, delay and failure.

## External comparison

Consulted 2026-12-27. Primary documents only, no code, tables or licensed assets reused.

* [Raspberry Pi Pico SDK 2.1.1 DMA header](https://raw.githubusercontent.com/raspberrypi/pico-sdk/2.1.1/src/rp2_common/hardware_dma/include/hardware/dma.h) documents abort and interrupt hazards including chained channels. Keep target-specific quiescence inside HAL. No SDK call or timing guarantee imposed on PB.
* [Linux DMA mapping guide](https://docs.kernel.org/core-api/dma-api-howto.html) explains corruption risks from cache-line sharing. Reserve the actual coherence granule. Linux mapping calls do not specify Pico behavior.
* [Zephyr DMA API](https://docs.zephyrproject.org/latest/hardware/peripherals/dma.html) describes channel state and static descriptor storage. Use offline allocation and ownership without adopting a driver hierarchy or scheduler.
* [W3C Pointer Events Level 3](https://www.w3.org/TR/pointerevents3/) includes cancellation of pointer streams. Translate cancellation into scoped control loss or release. Browser capabilities cannot establish raw HID parity.

## Replay obligations

Linux/Pi, browser/WASM, RP2040 and RP2350 Arm/Hazard3 need matching ready ranges, identity, order, loss and fault traces. V04 should compare range submissions with R269, wrap, partial failure, removal, stale completion and continued PB. V05 owns SPI versus native SD evidence. V07 checks bank contention, clock, IRQ, service and reuse. Replay display stride, partial repaint, touch cancellation, control saturation and independent USB/TDM deadlines. V08 compares Tracks/Rhythm PC/WASM exact PCM and cuts, missing flip, held B, stale releases, polyphonic chords, chained 31/32 transition with seeded play/skip, automation and choke, local and lead-compensated remote actions. Record bounds, misses and teardown. Check byte-identical originals, scoped edit preserving unknowns and preview cancellation before any separate restricted copy. No current device equivalence claim.

## Inventory crosswalk

Inventory 07 supplies the full unit/capability set. Each role below identifies a HAL crossing or an explicit higher-layer boundary.

| Unit | Coverage | HAL responsibility or boundary |
|---|---|---|
| P01 · MIDI transforms and event routing | M14, M15, M16, M17, M18 | Receive and emit ordered port windows |
| P02 · Timed MIDI generators | M19, M35, M36 | Schedule before MIDI output cut |
| P03 · Audio mixer and conditioning | M20, M22, M23 | Bind completed PCM and future TX |
| P04 · Modulation processors | M24, M25, M26 | Map normalized values to lanes |
| P05 · Musical transport and sync | M28, M29 | Count frames and System clock independently |
| P06 · Sequencer and automation player | M30, M34, M37 | Prepare future events and scenes |
| P07 · MIDI history and record tap | M33 | Record delivered input before retirement |
| P08 · Reference synth and voice primitives | M50, M53, M54, M55 | Render into bound SRAM |
| P09 · FM and phase-modulation synth | M51 | FM uses local working tables |
| P10 · Additive, harmonic and formant synth | M52 | Additive uses local tables |
| P11 · Sample and GM playback | M56, M58 | Read validated ready PCM |
| P12 · Drum instrument and kits | M57 | Pin kit ranges through cuts |
| P13 · Instrument rack and layered voice engine | M49, M59 | Keep allocation above HAL |
| P14 · Delay and modulated delay effects | M60, M62 | History access within D01 |
| P15 · Reverb and spatial return | M61 | Return lanes and private tails |
| P16 · Amplitude, nonlinear and dynamics effects | M63, M64 | PCM and control bindings |
| P17 · Resample and PCM conversion | M65 | Adapt rates and physical formats |
| P18 · Audio analysis and test signals | M66 | Meter frozen input, test lanes |
| P19 · Legacy DSP-VM and interpreted MSP | M68, M69 | No direct device calls in VM |
| P20 · Mixed-I/O native reference and extension SDK | M70 | Typed mixed ports |
| P21 · Audio capture and tape runtime | M78, M79 | Capture and drain ready ranges |
| P22 · MIDI–CV/Gate mapping | M84 | Map calibrated CV and gate edges |
| P23 · Network and MIDI Room coordinator | M90 | Network packet adaptation and session loss |
| P24 · Stream and prefetch manager | M77 | Prime, batch and collect transfers |
| I01 · APC Key 25 surface | M39 | MIDI keybed and panel feedback |
| I02 · P85 Wrap and generic piano surface | M40 | Scoped detach and pedal input |
| I03 · Local panel and gesture surface | M41 | Buttons, encoders and debounce |
| I04 · Key Lights and pixel/LED feedback | M42, M47 | Pixel strip refresh and ownership |
| I05 · HID/XY modulation surface | M43 | Relative, absolute and contact input |
| I06 · Web/desktop/mobile session surface | M44 | Virtual controls and session loss |
| I07 · LCD HAT surface | M45 | RGB565 tile and joystick |
| I08 · OLED and text/status renderer | M46 | OLED page updates |
| I09 · Control Learn and gesture macros | M48 | Learn normalized events above HAL |
| I10 · Library browser and mMedia surface | M83 | Audition from prepared assets |
| I11 · Lua runtime and programmable console | M72 | Byte console above CDC |
| L01 · Patchbay and graph-control library | M13, M21 | Coherent binding revisions |
| L02 · Shared values and parameter library | M27 | Control calibration boundary and values |
| L03 · Session and applied-state library | M38 | Applied state separate from device completion |
| L04 · Sequencer manager and MIDI editing library | M31, M32 | Prepare score outside adapter |
| L05 · Asset, program and instrument library | M71, M74 | Resolve pinned asset generation |
| L06 · VFS and object-store library | M73 | Submit storage and durability operations |
| L07 · Media import and file codecs | M75, M76 | Decode files outside PB |
| L08 · Project persistence, take management and recall | M80, M82 | Save barriers and recall |
| E01 · Bootstrap and recovery | M01 | Initialize hardware before service |
| E02 · Core runtime / kernel | M02, M03, M04, M05, M06 | Own timeline and service budgets |
| E03 · Early UI / BIOS | M07 | Startup controls and display |
| E04 · Device and stack registry | M09 | Pin device identity and capability |
| E05 · Stack and compute deployment | M10 | Provision outside musical traffic |
| E06 · TDM and remote buffer exchange | M11 | Replicate timed local ranges |
| E07 · Diagnostics and minimal console | M12 | Bounded diagnostic byte sink |
| E08 · Numerical and native primitives | M67 | Format arithmetic helpers |
| E09 · Performance and prepared-image manager | M08, M81 | Drain before image switch |
| T01 · Configuration compiler and authoring | M85 | Describe endpoint profiles |
| T02 · Native compiler, packer and offline linker | M86 | Place SRAM code and descriptors |
| T03 · Resource and timing planner / deployment builder | M87 | Admit bus, bank, service and lead |
| T04 · Workbench, editor and simulator | M88 | Simulate independent completion |
| T05 · Test, probe and conformance tools | M89 | Replay timing, removal and corruption |
