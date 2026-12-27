# D12 · Distributed evidence and scope

Evidence cutoff 2026-12-27. Primary 8b73e28d6c8e98d3b19c9171ff56ce88addd7a5b. Read firmware/architecture 01, 02, 05 and 08, hardware/compute README and gpio_map.csv, inventory 03 and 07. Traced [four inputs](handoff.json) through 111 unique predecessor commits via git show. Checked final headers D01 through D11 including D03R and D04R. D01 supplies local storage and absolute block range. D05 owns actual transfers, D06 dispatch, D10 placement and activation, D11 evidence. Only D01 is needed to compile this header.

## What changes at a processor boundary

A direct pointer or branch stays inside its address space. Identical numerical addresses on different chips denote different storage. A barrier across receivers would make a missing service stall healthy paths. Instead copy a bounded logical record once per hop, close each local interval independently and give the producer's own listener the same effective time. Prefer a fixed schema and receiver depth selected per route to a universal maximum-size lane. Fixed copying costs bandwidth but allows sender memory reuse without waiting for remote retirement. Zero-copy DMA can still apply inside one address space using D01 and D05. No sender may infer completion from receiver speed.

Absolute stamps plus a bounded arrival window let one occupancy bit of information per cell suffice. A last-value mailbox alone would lose ordered events. A reorder map with retries would need more space and a deadline policy. Take the first complete valid copy, refuse duplicates and explicitly close gaps. A sender skip and receiver gap are separate observations. Keep history in D01 instead of retaining a second archive in the ingress queue. Metadata checks are per block, fixed-width copying is per payload. Never convert instruction counts to wall-clock proof.

## Sources and contradictions

Firmware paths are relative to the R204–284 evidence bundle. Revisions identify immutable source snapshots. Archived measurements below are prior work. [Checks](acceptance.md) distinguish current execution from inspection.

| Evidence | Decision or limitation |
|---|---|
| v1 [mod_DSP.h](https://github.com/NevynIt/miniMIDI/blob/9359436d5cf6137abbd656464a5a588884ff2297/src/mod_DSP.h#L66-L74), [mod_USB_Audio.cpp](https://github.com/NevynIt/miniMIDI/blob/9359436d5cf6137abbd656464a5a588884ff2297/src/mod_USB_Audio.cpp#L171-L225) | DSP at zero, USB reads previous and writes following. In the TDM reference zero is in flight. Preserve independent cursors and exclude partial reads instead of translating offsets literally |
| labs/audio-buffers/docs/adr/0006–0013, src/wire.hpp, docs/results/README.md and R21 fcdb661d results/cases.csv | Physical R02 ordinary leads passed. Slow +1 lost 62 assignments per loaded take. Independent WASM R21 also shows 62. +2 worked there with extra latency. Do not prescribe it for every route. Preserve original slot identity, prepared history and ordered MIDI. Old 16-position lane advertisement and burst queues are profile examples |
| R237 103e53d1 link.c, replay.c and golden.csv | Replay spans 2^32 blocks. Shifted source 10 missed target 12 and 13 recovered. Keep local placement, whole control versions, duplicate refusal and gap semantics. Drop four-message, lead 0–3 and fixed virtual packet assumptions. Preserve D02 sub-block offsets. R237's four-message wire layout alone cannot carry the whole D02 window |
| R254 97c56bb4 controller.py, trace.json | 24 failure scenarios across three private emulated M33 address spaces. Halt, reset, copy, verification, initialization and start can fail separately. Use fresh generations and local withdrawal. Mock SWD and memory input do not establish physical independence |
| R281 f8be46cf receiver.h, trace.json | Powered RP2040 proxy, probe-controlled core takeover and UART trials. Ordered bytes, integrity check and separate grant are useful. Its 792-byte payload and private 4096-byte scratch layout are not universal. No autonomous cold worker boot |
| R280 94c52eb1 run.c, fault.json, evidence.txt | A probe first installed the receiver. A powered M33 and M0+ then exchanged one 32-bit word per direction per frame. Scheduled transfer of 792 bytes at one byte/frame took 16.5 ms of payload time. Grant at 800, first note at 832, return at 867. Four clean runs observed 35 frames from block start to output including FIFO delay. A bit error, short transfer and stale begin set flags 1, 2 and 4. Keep output muted on failure. Two polling cores and reduced width do not establish production margins |
| R283 d4924d9e lanes.c, replay.py, build/0–3.json | Five virtual streams, lead two. Fault at source 32 removes 32–35, hence targets 34–37 after in-flight data drains. Rejoin source 36, frame 1152, with fresh attack. Other lanes retained hashes. The four-block outage is scripted. It cannot size a real reload or prove five physical lanes |

## Compute A0 constraints

The b3275158 engineering floorplan is a proposal. Base provides slot grants and clocks. One discovery module has four logical RP2350A nodes. N0 boots from local NOR and may process audio. Flashless N1–3 require N0 bootstrap. No routing of all worker audio through N0. Optional PSRAM is manifest-dependent. Verify ROM probing, QMI initialization, mapped capacities, reset behavior and power sequencing independently. Never assume a second QMI chip doubles bandwidth.

Candidate GP2–5 observe the four shared MCU_D lanes. GP14 and GP15 receive bit and frame clocks. Base supplies 12.288 MHz and 48 kHz, eight 32-bit words per frame per lane with upper PCM16 and lower message16. No automatic lane per chip. D12 uses one writer per active lane until guarded handoffs are qualified. Codec nets pass through. PIO direction controls drive. RESET_RELEASE on GP29 is sensed, with no external output-enable gate. Boot as inputs. Verify high impedance and behavior on lost clocks before any reassignment. The old 64-frame bench target does not supersede 32-frame PB.

N0 candidate GP16 is common SWCLK, GP17–19 are separate SWDIO, GP20–22 control worker RUN via open-drain reset circuitry. Only one active debug transaction. Verify isolation of other branches, default held reset and RP2350 dormant activation. Keep GP26/27 local I²C and GP28 shared IRQ constraints. A resident replacement receiver cannot bootstrap itself. No additional pins, blind memory discovery or background debug bandwidth assumed. Controlled TDM staging is optional. Its receiver, protected stack, grant path, staging space and transfer traffic must survive the operation independently of the code being replaced. R280 demonstrates feasibility after bootstrap only.

## External comparison · accessed 2026-12-27

* [Raspberry Pi RP2350 datasheet, debug architecture](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf#page=86) describes the shared debug port and dormant power-up state. Use RP2350-aware bootstrap and verify actual wiring. This says nothing about autonomous N0 implementation or board electrical qualification. Moving vendor document, reference only.
* [IETF RFC 3550 §5.1](https://www.rfc-editor.org/rfc/rfc3550.html#section-5.1), July 2003. Its distinction between sampling time and packet arrival supports source stamping. Use the existing absolute block and epoch domain instead of RTP sequence recovery, playout estimation or session machinery. Reference only under the RFC notice.

No third-party implementation or text imported. The five Firmware bundles carry MIT notices. Earlier sources inform behavior only.

## Profile replay

Tracks chords, sustain and independent releases and Rhythm flips, retriggers and choke require different peak event and asset budgets. Preserve seeded choices, automation, chain boundaries and ordered frame 31 to 0 delivery. Budget asset prefetch before a remote flip. A missed cut must not backdate an event. Pin the previous assets until all readers and transfers retire. Keep original archives, opaque bytes and pre-save loss consent in the D11 path. R187–203 first-pattern and sample projections are not proof of complete distributed replay. V08 remains open. Use the same records for both profiles and unrestricted projects.

## Inventory

The 57 unit rows are joined against 90 primary assignments in inventory 03 and 07. Direct identifies D12 use. Compose identifies the other owner. Local work needs no remote calls. Coverage is by inspection unless named in the probes.

| Unit | Capabilities | Entries | Boundary |
|---|---|---|---|
| P01 · MIDI transforms and event routing | M14, M15, M16, M17, M18 | PB | Direct · ordered D02 records, shared frame identity and release recovery |
| P02 · Timed MIDI generators | M19, M35, M36 | PB | Direct · ordered D02 records, shared frame identity and release recovery |
| P03 · Audio mixer and conditioning | M20, M22, M23 | PB | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P04 · Modulation processors | M24, M25, M26 | PB | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P05 · Musical transport and sync | M28, M29 | PB | Direct · ordered D02 records, shared frame identity and release recovery |
| P06 · Sequencer and automation player | M30, M34, M37 | PB | Direct · ordered D02 records, shared frame identity and release recovery |
| P07 · MIDI history and record tap | M33 | PB | Direct · ordered D02 records, shared frame identity and release recovery |
| P08 · Reference synth and voice primitives | M50, M53, M54, M55 | PB | Compose · D03R private voices, fresh attack on rejoin, D07 asset pins |
| P09 · FM and phase-modulation synth | M51 | PB | Compose · D03R private voices, fresh attack on rejoin, D07 asset pins |
| P10 · Additive, harmonic and formant synth | M52 | PB | Compose · D03R private voices, fresh attack on rejoin, D07 asset pins |
| P11 · Sample and GM playback | M56, M58 | PB | Compose · D03R private voices, fresh attack on rejoin, D07 asset pins |
| P12 · Drum instrument and kits | M57 | PB | Compose · D03R private voices, fresh attack on rejoin, D07 asset pins |
| P13 · Instrument rack and layered voice engine | M49, M59 | PB | Compose · D03R private voices, fresh attack on rejoin, D07 asset pins |
| P14 · Delay and modulated delay effects | M60, M62 | PB | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P15 · Reverb and spatial return | M61 | PB | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P16 · Amplitude, nonlinear and dynamics effects | M63, M64 | PB | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P17 · Resample and PCM conversion | M65 | PB / Callable | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P18 · Audio analysis and test signals | M66 | PB / RR | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P19 · Legacy DSP-VM and interpreted MSP | M68, M69 | PB if qualified | Compose · node-local runtime, declare mixed streams separately |
| P20 · Mixed-I/O native reference and extension SDK | M70 | PB / RR / Callable | Compose · node-local runtime, declare mixed streams separately |
| P21 · Audio capture and tape runtime | M78, M79 | PB | Compose · D05 transfers, D07 deadlines, explicit network clock bridge |
| P22 · MIDI–CV/Gate mapping | M84 | PB | Compose · D05 transfers, D07 deadlines, explicit network clock bridge |
| P23 · Network and MIDI Room coordinator | M90 | RR | Compose · D05 transfers, D07 deadlines, explicit network clock bridge |
| P24 · Stream and prefetch manager | M77 | RR / mandatory service | Compose · D05 transfers, D07 deadlines, explicit network clock bridge |
| I01 · APC Key 25 surface | M39 | RR / PB if required | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I02 · P85 Wrap and generic piano surface | M40 | RR / PB if required | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I03 · Local panel and gesture surface | M41 | RR | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I04 · Key Lights and pixel/LED feedback | M42, M47 | RR | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I05 · HID/XY modulation surface | M43 | RR / PB as required | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I06 · Web/desktop/mobile session surface | M44 | RR | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I07 · LCD HAT surface | M45 | RR | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I08 · OLED and text/status renderer | M46 | RR | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I09 · Control Learn and gesture macros | M48 | RR / Callable | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I10 · Library browser and mMedia surface | M83 | RR | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I11 · Lua runtime and programmable console | M72 | RR / Callable | Local · offline D09 scripts cannot gate the wire deadline |
| L01 · Patchbay and graph-control library | M13, M21 | Callable | Compose · D08 route cut and applied values, serialize remote requests |
| L02 · Shared values and parameter library | M27 | Callable | Compose · D08 route cut and applied values, serialize remote requests |
| L03 · Session and applied-state library | M38 | Callable | Compose · D08 route cut and applied values, serialize remote requests |
| L04 · Sequencer manager and MIDI editing library | M31, M32 | Callable | Compose · D08 route cut and applied values, serialize remote requests |
| L05 · Asset, program and instrument library | M71, M74 | Callable | Local · pin assets, prepare verified package bytes before deployment |
| L06 · VFS and object-store library | M73 | Callable | Local · pin assets, prepare verified package bytes before deployment |
| L07 · Media import and file codecs | M75, M76 | Callable / offline | Local · pin assets, prepare verified package bytes before deployment |
| L08 · Project persistence, take management and recall | M80, M82 | Callable | Local · pin assets, prepare verified package bytes before deployment |
| E01 · Bootstrap and recovery | M01 | Startup | Compose · resident bootstrap and independent recovery UI |
| E02 · Core runtime / kernel | M02, M03, M04, M05, M06 | PB / Callable / startup | Direct · D06 cursor, D10 stopped groups and per-node start authorization |
| E03 · Early UI / BIOS | M07 | Startup | Compose · resident bootstrap and independent recovery UI |
| E04 · Device and stack registry | M09 | RR / Callable | Direct · discovery identity, worker ticket, writer ownership and copied streams |
| E05 · Stack and compute deployment | M10 | Callable / maintenance | Direct · discovery identity, worker ticket, writer ownership and copied streams |
| E06 · TDM and remote buffer exchange | M11 | Mandatory service / PB / Callable | Direct · discovery identity, worker ticket, writer ownership and copied streams |
| E07 · Diagnostics and minimal console | M12 | Callable / RR | Compose · offline fault counters, no synchronous logging in PB |
| E08 · Numerical and native primitives | M67 | Callable | Local · include helpers in the linked SRAM closure |
| E09 · Performance and prepared-image manager | M08, M81 | Callable / maintenance | Direct · D06 cursor, D10 stopped groups and per-node start authorization |
| T01 · Configuration compiler and authoring | M85 | Offline | Compose · D10 images and D11 per-node and cross-link checks |
| T02 · Native compiler, packer and offline linker | M86 | Offline | Compose · D10 images and D11 per-node and cross-link checks |
| T03 · Resource and timing planner / deployment builder | M87 | Offline | Compose · D10 images and D11 per-node and cross-link checks |
| T04 · Workbench, editor and simulator | M88 | Offline | Compose · replay traces and qualify clocks, isolation, interference and recovery |
| T05 · Test, probe and conformance tools | M89 | Offline | Compose · replay traces and qualify clocks, isolation, interference and recovery |
