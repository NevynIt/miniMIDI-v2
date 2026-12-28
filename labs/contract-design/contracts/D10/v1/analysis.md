# D10 · What must survive the link

Evidence cutoff 2026-12-27. Primary b5c77d191f14008093f22fbc7f291f25b84c3fd2, architecture 02/03/05/08 and inventory 03/07. History 3a51b721 consolidates modular execution. The [four pins](handoff.json) lead through 93 distinct predecessors. D03R supplies the C ABI, D04R the call evidence and D06 the schedule. D09 supplies an example of a conditional service with no live qualification. Only D03R enters the include graph directly.

## Choices

Adopt the architecture's reusable target variant and profile-specific image. Keeping ELF for offline tools preserves symbol and relocation evidence. A flat prefix and zero tail give the stopped owner one linear transfer without a symbol table or section interpreter. Padding may consume transport space. Scattered destinations need separate reserved images or a new format. A full on-device ELF resolver would also need ISA-specific patch logic, scratch and failure recovery. A per-instance linked executable would repeat immutable code. Share it where contexts suffice. Permit direct specialization of stable addresses where measured. Avoid a mandatory function table lookup per sample.

Trust boundary matters. A successful catalogue check establishes neither integrity nor that a binary implements the declared schema. A plan number indexes verified evidence. The offline producer must compare file and memory maps, detect arithmetic overflow and reject conflicting identities. The resident adapter must verify the approved plan, target and bytes before stage. No untrusted binary parser, sandbox, compiler, hardware loader or live swap protocol is implemented. Application algorithms stay outside the header.

## Internal evidence

Paths beginning R refer to the Firmware evidence bundle. Its FIRMWARE.md indexes R204–284. Revisions below identify bundle REVISION files by prefix. Inspected results are separate from the [fresh checks](acceptance.md).

| Source | Observation and decision |
|---|---|
| v1 [App.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/App.cpp), App::Init | Lua registration, early stdio and split-core setup have real ordering. Keep startup prerequisites explicit. Do not require a Lua dependency or hard-code the singleton sequence |
| labs/dsp-vm/docs/adr/0019, R16 README, R17 abi.hpp and results/bench.csv, history a5738652 | Keep named resources and SRAM closure. A successful recorded voice take and narrow flash/VM comparisons cannot certify a new linked closure. Relax R17's static storage restrictions only for explicitly owned and initialized regions |
| R35 pool.hpp, pack.py and README, R36 results/stages.csv, R132 PACK.md under labs/dsp-vm | R35's 1 KiB pages and compaction give way to stopped 2 KiB reservations. Setup and rendering have separate costs. Atlas shared a table and envelope across 128 programs via two ABS32 imports. Retain independent trust and sharing, drop fixed slot numbers and the old 48-frame ABI |
| R213 5da3a0b6 r213/pack.py, R234 0f82d7eb linker.py, check.py and evidence.txt | Two Arm variants, ABS32 and THM_CALL. At both bases M0+ used 792 bytes and M33 780. Direct AAAA versus context AABB isolates an immutable sink. Allow a direct module to receive a separate mutable view. Missing, duplicate, misaligned and bad branch cases failed. Mutual Thumb pointers linked and init cycle failed |
| R236 3967d374 loader.c and trace.json via README, R255 148e2642 actions.txt and evidence.txt | Range, Thumb entry, overlap, CPU and phase checks precede activation. The 1024-byte cap and ten spans were fixture limits. R255 records 39 transitions and nine blocks. Keep explicit quiescence and fresh start, avoid assuming selection means installation |
| R252 6dde7bde audit.py, README and evidence.txt | Unknown BLX, event cap, watchdog and flash access rejected. Three unvisited M33 offsets and emulator hook limitations leave gaps. Counts alone cannot prove elapsed time or reachability |
| R267 7f0dee29 mixed.c, scale.c, check.py, out/*.json | A mixed event/audio entry calls scale267. Its one-event, 136-byte context is workload-specific. Rechecked actual object placement independently. Never infer portable ABI from matching PCM |

Local v2 and the listed Firmware packages carry MIT notices. No external implementation copied. V1 used for behavior only. Earlier experiments guide the design wherever consistent with current architecture.

## External comparison · accessed 2026-12-27

* [System V ELF gABI 4.3 draft §6](https://gabi.xinuos.com/elf/06-reloc.html) distinguishes explicit and implicit addends and symbol-based relocation. Use the existing object records offline. The generic specification alone cannot encode a Thumb branch. Reference only, no redistribution assumed.
* [Arm AAELF32 2025Q1](https://github.com/ARM-software/abi-aa/blob/2025Q1/aaelf32/aaelf32.rst) describes static relocations 2 and 10, Thumb state and the encoded BL addend. Use the toolchain's semantics and reject unsupported forms. CC BY-SA 4.0 with additional Arm patent terms. No text or code imported.
* [GNU ld 2.44 options](https://sourceware.org/binutils/docs-2.44/ld/Options.html) supports retained relocation records for post-link analysis. Keep the audit ELF off device. Retained metadata gives no permission to move active code. Manual GFDL 1.3 or later. No linker code embedded.

## Inventory crosswalk

The 57 unit rows below were joined against all 90 primary capability assignments in firmware/inventory/03 and 07. Each capability occurs once. These are inspection decisions, not 57 executions. Direct means D10 packaging applies. Compose means other contracts or owners provide the listed behavior. Separate means the tool or resident bootstrap remains outside the loaded closure.

| Unit | Capabilities | Entry shape | D10 boundary |
|---|---|---|---|
| P01 · MIDI transforms and event routing | M14, M15, M16, M17, M18 | PB | Direct · D02 ordered windows, D03R job, clock and edit ownership external |
| P02 · Timed MIDI generators | M19, M35, M36 | PB | Direct · D02 ordered windows, D03R job, clock and edit ownership external |
| P03 · Audio mixer and conditioning | M20, M22, M23 | PB | Direct · shared kernel, separate history and D01 views, include helper closure |
| P04 · Modulation processors | M24, M25, M26 | PB | Direct · shared kernel, separate history and D01 views, include helper closure |
| P05 · Musical transport and sync | M28, M29 | PB | Direct · D02 ordered windows, D03R job, clock and edit ownership external |
| P06 · Sequencer and automation player | M30, M34, M37 | PB | Direct · D02 ordered windows, D03R job, clock and edit ownership external |
| P07 · MIDI history and record tap | M33 | PB | Direct · D02 ordered windows, D03R job, clock and edit ownership external |
| P08 · Reference synth and voice primitives | M50, M53, M54, M55 | PB | Direct · shared immutable tables and D03R private voices, D07 pins assets |
| P09 · FM and phase-modulation synth | M51 | PB | Direct · shared immutable tables and D03R private voices, D07 pins assets |
| P10 · Additive, harmonic and formant synth | M52 | PB | Direct · shared immutable tables and D03R private voices, D07 pins assets |
| P11 · Sample and GM playback | M56, M58 | PB | Direct · shared immutable tables and D03R private voices, D07 pins assets |
| P12 · Drum instrument and kits | M57 | PB | Direct · shared immutable tables and D03R private voices, D07 pins assets |
| P13 · Instrument rack and layered voice engine | M49, M59 | PB | Direct · shared immutable tables and D03R private voices, D07 pins assets |
| P14 · Delay and modulated delay effects | M60, M62 | PB | Direct · shared kernel, separate history and D01 views, include helper closure |
| P15 · Reverb and spatial return | M61 | PB | Direct · shared kernel, separate history and D01 views, include helper closure |
| P16 · Amplitude, nonlinear and dynamics effects | M63, M64 | PB | Direct · shared kernel, separate history and D01 views, include helper closure |
| P17 · Resample and PCM conversion | M65 | PB / Callable | Direct · shared kernel, separate history and D01 views, include helper closure |
| P18 · Audio analysis and test signals | M66 | PB / RR | Direct · shared kernel, separate history and D01 views, include helper closure |
| P19 · Legacy DSP-VM and interpreted MSP | M68, M69 | PB if qualified | Direct · declare mixed schemas and imports, bound interpreter separately |
| P20 · Mixed-I/O native reference and extension SDK | M70 | PB / RR / Callable | Direct · declare mixed schemas and imports, bound interpreter separately |
| P21 · Audio capture and tape runtime | M78, M79 | PB | Compose · D05 transfers, D07 storage or D12 delivery progress independently |
| P22 · MIDI–CV/Gate mapping | M84 | PB | Compose · D05 transfers, D07 storage or D12 delivery progress independently |
| P23 · Network and MIDI Room coordinator | M90 | RR | Compose · D05 transfers, D07 storage or D12 delivery progress independently |
| P24 · Stream and prefetch manager | M77 | RR / mandatory service | Compose · D05 transfers, D07 storage or D12 delivery progress independently |
| I01 · APC Key 25 surface | M39 | RR / PB if required | Compose · typed service or PB entry, D08 applied state, separate device ownership |
| I02 · P85 Wrap and generic piano surface | M40 | RR / PB if required | Compose · typed service or PB entry, D08 applied state, separate device ownership |
| I03 · Local panel and gesture surface | M41 | RR | Compose · typed service or PB entry, D08 applied state, separate device ownership |
| I04 · Key Lights and pixel/LED feedback | M42, M47 | RR | Compose · typed service or PB entry, D08 applied state, separate device ownership |
| I05 · HID/XY modulation surface | M43 | RR / PB as required | Compose · typed service or PB entry, D08 applied state, separate device ownership |
| I06 · Web/desktop/mobile session surface | M44 | RR | Compose · typed service or PB entry, D08 applied state, separate device ownership |
| I07 · LCD HAT surface | M45 | RR | Compose · typed service or PB entry, D08 applied state, separate device ownership |
| I08 · OLED and text/status renderer | M46 | RR | Compose · typed service or PB entry, D08 applied state, separate device ownership |
| I09 · Control Learn and gesture macros | M48 | RR / Callable | Compose · typed service or PB entry, D08 applied state, separate device ownership |
| I10 · Library browser and mMedia surface | M83 | RR | Compose · typed service or PB entry, D08 applied state, separate device ownership |
| I11 · Lua runtime and programmable console | M72 | RR / Callable | Compose · D09 offline until expiry proof |
| L01 · Patchbay and graph-control library | M13, M21 | Callable | Direct · versioned callable exports, D08 owns visibility |
| L02 · Shared values and parameter library | M27 | Callable | Direct · versioned callable exports, D08 owns visibility |
| L03 · Session and applied-state library | M38 | Callable | Direct · versioned callable exports, D08 owns visibility |
| L04 · Sequencer manager and MIDI editing library | M31, M32 | Callable | Direct · versioned callable exports, D08 owns visibility |
| L05 · Asset, program and instrument library | M71, M74 | Callable | Direct · pin shared providers, keep codecs and storage waits outside PB |
| L06 · VFS and object-store library | M73 | Callable | Direct · pin shared providers, keep codecs and storage waits outside PB |
| L07 · Media import and file codecs | M75, M76 | Callable / offline | Direct · pin shared providers, keep codecs and storage waits outside PB |
| L08 · Project persistence, take management and recall | M80, M82 | Callable | Direct · pin shared providers, keep codecs and storage waits outside PB |
| E01 · Bootstrap and recovery | M01 | Startup | Separate · independent resident boot and recovery closure |
| E02 · Core runtime / kernel | M02, M03, M04, M05, M06 | PB / Callable / startup | Compose · resident staging and ordered activation, D06 owns start and dispatch |
| E03 · Early UI / BIOS | M07 | Startup | Separate · independent resident boot and recovery closure |
| E04 · Device and stack registry | M09 | RR / Callable | Compose · declare HAL, communication and diagnostic dependencies and deadlines |
| E05 · Stack and compute deployment | M10 | Callable / maintenance | Compose · declare HAL, communication and diagnostic dependencies and deadlines |
| E06 · TDM and remote buffer exchange | M11 | Mandatory service / PB / Callable | Compose · declare HAL, communication and diagnostic dependencies and deadlines |
| E07 · Diagnostics and minimal console | M12 | Callable / RR | Compose · declare HAL, communication and diagnostic dependencies and deadlines |
| E08 · Numerical and native primitives | M67 | Callable | Direct · audit every helper and its SRAM placement |
| E09 · Performance and prepared-image manager | M08, M81 | Callable / maintenance | Compose · resident staging and ordered activation, D06 owns start and dispatch |
| T01 · Configuration compiler and authoring | M85 | Offline | Separate · author manifest, link and validate allocation and timing offline |
| T02 · Native compiler, packer and offline linker | M86 | Offline | Separate · author manifest, link and validate allocation and timing offline |
| T03 · Resource and timing planner / deployment builder | M87 | Offline | Separate · author manifest, link and validate allocation and timing offline |
| T04 · Workbench, editor and simulator | M88 | Offline | Separate · inspect map and compare independent builds and traces |
| T05 · Test, probe and conformance tools | M89 | Offline | Separate · inspect map and compare independent builds and traces |

## Circuit and target limits

R187–203 first-pattern projections and byte preservation are partial evidence. Tracks polyphony and sustained releases and Rhythm flips and choke use the same package mechanism. Keep frame 31 to 0 order, retriggers, automation, seeded probability and scene cuts in prepared work. Preserve original bytes, assets and unknown fields outside executable images. D11 validates profile limits and reports unsupported, approximated and discarded features before explicit consent to export a separate copy. Never restrict the unrestricted project or dispatch on a format tag. V08 still needs both profiles. Repeat placement, omission, recovery and playback on respective MCU, Pi, PC, browser and mobile builds before claiming parity.
