# D10 · Approved native package contract

The planner, runtime and independent consumer approved the same revision. Header SHA-256 `7e75faf66215df19b7eb6b5ff17d7c1f00615dedba691e76add433a2d6c1aa06`.

| Evidence | Immutable revision |
|---|---|
| Header and acceptance | a7d9919d4dbffd84d6c0d59e0f9a08221f76b871 |
| Planner | a12fd28493bef408cb159b129daf8d77c1e41780 |
| Runtime | e6c453c0634694b061b901355550e9ba65a6618b |
| Consumer and playback | f8e14ed3d24f34785d636ac1e90977ebba07d2ef |

1. **Independent extension.** A counter remembers the last nonzero sign across silence and block boundaries. After stopped replacement it rejects an invalid setup, recovers on restaging and reports two crossings. The voice and counter use the same activation path.
2. **Remove examples.** The include-only build needs D03R, D02 and D01. Section placement, oscillator, counter, application schemas and audio preview remain in consumer files.
3. **Coverage.** Two x86-64 links place the helper at distinct addresses. Three private jobs share code and switch output views. The browser and native builds render matching PCM. Earlier Arm object comparisons establish placement evidence only. No execution from scratch bytes, general ELF parser, automated dependency inference, cache maintenance or physical timing qualification.
4. **Uniform planning.** Verify every group before overwrite. Earlier providers prepare before consumers. Mutual connection peers prepare in one group. Link cycles alone add no ordering constraint. The second planner probe retired rows 3 and 2 after connection failure, then the owner retired provider 1. Successful retirement followed the same order. Group proof adds no playback scan.
5. **Unused cost.** Fixed resident builds omit Slot. On x86-64 two slots and three rows cost 168 bytes before state, payload and stacks. The host voice prefix occupied 310 bytes including spacing and the counter 214. Charge whole 2048-byte residence units and separate aligned 64-byte state cells. The preview adds a 96,000-float buffer and a Web Audio copy. A fixed smaller mix could omit unused jobs. Charge all three in this player.

The [five-test record](acceptance.md) preserves repository-relative references to D10/v1/analysis.md at b350d55a2446a46ff994912aef7ccf63e755eaa6. Its coverage follows.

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
