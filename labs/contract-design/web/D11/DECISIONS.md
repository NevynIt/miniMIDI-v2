# D11 · Approved configuration contract

The planner, runtime and independent consumer approved the same revision for functional replay. Header SHA-256 `53ac05cd0b4acb9c00c9cae9dbeb2f8053961e4f11ab7401fcb79cb6f213d906`. No physical profile is qualified here.

| Evidence | Immutable revision |
|---|---|
| Header and acceptance | a72e829a8ef26c719d940765f3e17f01019c9892 |
| Planner | 970b290ea01b83da49cc5c7dc5f3de44eb2d1c9e |
| Runtime | ff044453a83b12f0433dfd4f9b86a0e1bc07f27d |
| Consumer and player | 61a99624880f8bc7d429d4db1e83025565b4f87a |

1. **Independent extension.** A tactile count-in combines a two-input mixer, two voices and one or two services. The extra service shares code but changes the rotation. The first owner now needs 136 frames instead of 104. Keep UI choices and cue strength in the consumer.
2. **Remove examples.** The include-only build uses D10 and D06 plus D03R, D02 and D01. The kernel builds independently. D07 readiness and D08 applied state remain owner obligations.
3. **Coverage.** A 51-event peak fits. A 53-event peak fails. The compact profile exposes a pin collision and, after an explicit pin move, insufficient mixer capacity. The expanded profile permits replay. External PB memory, unsupported emulation and stale evidence fail. Both playable presets match native PCM. Tests use synthetic target resources and actual linked file digests.
4. **Uniform planning.** Moving only half of a paired job fails. Moving both entries can leave an unchanged service short of lead even when CPU reserves fit. In the runtime probe 108 frames failed and 109 required a fresh profile. Recheck both cores and retain the source revision with each diagnostic. Zero is a valid row index.
5. **Unused cost.** On x86-64 Node occupies 144 bytes, Job 32, Deadline 16 and Report 20. The second cue adds a cell, pin, demand, turn and deadline. It shares the single-turn reserve. The checker adds no target playback work. The preview separately holds 96,000 floats and a Web Audio copy.

The [acceptance record](acceptance.md) retains repository-relative references to D11/v1/analysis.md at 4f05f1b1215c4e3c31000aebc07eca3379001ed7. Its profile and inventory coverage follows. Circuit interchange, physical calibration and inter-node deployment remain separate validation work.

## Circuit constraints

Circuit R187 tree preservation, R191 pattern proof, R198 conversion limits, R200 audit.jsonl and R203 ZIP import constrain the adapters. Keep source archives and assets pinned separately from edits. Tracks independent sustain and chord state require real voice and release bounds. Rhythm flips and choke affect prefetch and same-track cuts. Preserve inter-track sustain, frame 31 to 0 order, retriggers, chained patterns, seeded probability and automation. A shared Rhythm roll cannot encode arbitrary separate velocities. Report the exact affected events and proposed approximation before consent. Never treat first-pattern projection as a lossless pack conversion. R200 supersedes R198 sample scheduling assumptions. No physical or V08 replay here.

## Inventory

The following joins inventory 07 unit rows and primary assignments against all 90 catalogue entries in inventory 03. Direct denotes normalized D11 checks. Compose identifies the other owner of behavior. Separate denotes tooling or initialization outside admission. These are inspection decisions, not execution claims.

| Unit | Capabilities | Entries | Required checks and boundary |
|---|---|---|---|
| P01 · MIDI transforms and event routing | M14, M15, M16, M17, M18 | PB | Direct · port schemas, D02 peak windows, history and ordered release limits |
| P02 · Timed MIDI generators | M19, M35, M36 | PB | Direct · port schemas, D02 peak windows, history and ordered release limits |
| P03 · Audio mixer and conditioning | M20, M22, M23 | PB | Direct · channels, scratch, D01 history, helper closure and PB sum |
| P04 · Modulation processors | M24, M25, M26 | PB | Direct · channels, scratch, D01 history, helper closure and PB sum |
| P05 · Musical transport and sync | M28, M29 | PB | Direct · port schemas, D02 peak windows, history and ordered release limits |
| P06 · Sequencer and automation player | M30, M34, M37 | PB | Direct · port schemas, D02 peak windows, history and ordered release limits |
| P07 · MIDI history and record tap | M33 | PB | Direct · port schemas, D02 peak windows, history and ordered release limits |
| P08 · Reference synth and voice primitives | M50, M53, M54, M55 | PB | Direct · D03R contexts, sharing policy, tables, simultaneous peaks and D07 assets |
| P09 · FM and phase-modulation synth | M51 | PB | Direct · D03R contexts, sharing policy, tables, simultaneous peaks and D07 assets |
| P10 · Additive, harmonic and formant synth | M52 | PB | Direct · D03R contexts, sharing policy, tables, simultaneous peaks and D07 assets |
| P11 · Sample and GM playback | M56, M58 | PB | Direct · D03R contexts, sharing policy, tables, simultaneous peaks and D07 assets |
| P12 · Drum instrument and kits | M57 | PB | Direct · D03R contexts, sharing policy, tables, simultaneous peaks and D07 assets |
| P13 · Instrument rack and layered voice engine | M49, M59 | PB | Direct · D03R contexts, sharing policy, tables, simultaneous peaks and D07 assets |
| P14 · Delay and modulated delay effects | M60, M62 | PB | Direct · channels, scratch, D01 history, helper closure and PB sum |
| P15 · Reverb and spatial return | M61 | PB | Direct · channels, scratch, D01 history, helper closure and PB sum |
| P16 · Amplitude, nonlinear and dynamics effects | M63, M64 | PB | Direct · channels, scratch, D01 history, helper closure and PB sum |
| P17 · Resample and PCM conversion | M65 | PB / Callable | Direct · channels, scratch, D01 history, helper closure and PB sum |
| P18 · Audio analysis and test signals | M66 | PB / RR | Direct · channels, scratch, D01 history, helper closure and PB sum |
| P19 · Legacy DSP-VM and interpreted MSP | M68, M69 | PB if qualified | Compose · finite linked paths and mixed port bounds, reject unsupported interpretation |
| P20 · Mixed-I/O native reference and extension SDK | M70 | PB / RR / Callable | Compose · finite linked paths and mixed port bounds, reject unsupported interpretation |
| P21 · Audio capture and tape runtime | M78, M79 | PB | Compose · D05 transfers, D07 readiness, lane claims, D12 transport and lead |
| P22 · MIDI–CV/Gate mapping | M84 | PB | Compose · D05 transfers, D07 readiness, lane claims, D12 transport and lead |
| P23 · Network and MIDI Room coordinator | M90 | RR | Compose · D05 transfers, D07 readiness, lane claims, D12 transport and lead |
| P24 · Stream and prefetch manager | M77 | RR / mandatory service | Compose · D05 transfers, D07 readiness, lane claims, D12 transport and lead |
| I01 · APC Key 25 surface | M39 | RR / PB if required | Direct · pin and bus conflicts, bounded service cadence and D08 ownership |
| I02 · P85 Wrap and generic piano surface | M40 | RR / PB if required | Direct · pin and bus conflicts, bounded service cadence and D08 ownership |
| I03 · Local panel and gesture surface | M41 | RR | Direct · pin and bus conflicts, bounded service cadence and D08 ownership |
| I04 · Key Lights and pixel/LED feedback | M42, M47 | RR | Direct · pin and bus conflicts, bounded service cadence and D08 ownership |
| I05 · HID/XY modulation surface | M43 | RR / PB as required | Direct · pin and bus conflicts, bounded service cadence and D08 ownership |
| I06 · Web/desktop/mobile session surface | M44 | RR | Compose · edit boundaries, revision and browsing workloads outside PB |
| I07 · LCD HAT surface | M45 | RR | Direct · pin and bus conflicts, bounded service cadence and D08 ownership |
| I08 · OLED and text/status renderer | M46 | RR | Direct · pin and bus conflicts, bounded service cadence and D08 ownership |
| I09 · Control Learn and gesture macros | M48 | RR / Callable | Compose · edit boundaries, revision and browsing workloads outside PB |
| I10 · Library browser and mMedia surface | M83 | RR | Compose · edit boundaries, revision and browsing workloads outside PB |
| I11 · Lua runtime and programmable console | M72 | RR / Callable | Compose · D09 offline until expiry qualification |
| L01 · Patchbay and graph-control library | M13, M21 | Callable | Compose · port schemas, D08 visibility and peak edits, inclusive D04R charges |
| L02 · Shared values and parameter library | M27 | Callable | Compose · port schemas, D08 visibility and peak edits, inclusive D04R charges |
| L03 · Session and applied-state library | M38 | Callable | Compose · port schemas, D08 visibility and peak edits, inclusive D04R charges |
| L04 · Sequencer manager and MIDI editing library | M31, M32 | Callable | Compose · port schemas, D08 visibility and peak edits, inclusive D04R charges |
| L05 · Asset, program and instrument library | M71, M74 | Callable | Compose · D07 pinned versions and staging peaks, separate codecs and loss reports |
| L06 · VFS and object-store library | M73 | Callable | Compose · D07 pinned versions and staging peaks, separate codecs and loss reports |
| L07 · Media import and file codecs | M75, M76 | Callable / offline | Compose · D07 pinned versions and staging peaks, separate codecs and loss reports |
| L08 · Project persistence, take management and recall | M80, M82 | Callable | Compose · D07 pinned versions and staging peaks, separate codecs and loss reports |
| E01 · Bootstrap and recovery | M01 | Startup | Separate · fixed bootstrap reservations and board compatibility |
| E02 · Core runtime / kernel | M02, M03, M04, M05, M06 | PB / Callable / startup | Compose · D10 groups, D06 schedule identity, D07 readiness and stopped replacement |
| E03 · Early UI / BIOS | M07 | Startup | Separate · fixed bootstrap reservations and board compatibility |
| E04 · Device and stack registry | M09 | RR / Callable | Direct · topology and device claims, mandatory service, contention and lead |
| E05 · Stack and compute deployment | M10 | Callable / maintenance | Direct · topology and device claims, mandatory service, contention and lead |
| E06 · TDM and remote buffer exchange | M11 | Mandatory service / PB / Callable | Direct · topology and device claims, mandatory service, contention and lead |
| E07 · Diagnostics and minimal console | M12 | Callable / RR | Direct · topology and device claims, mandatory service, contention and lead |
| E08 · Numerical and native primitives | M67 | Callable | Compose · D04R helper multiplicity, target numeric profile and reachable data |
| E09 · Performance and prepared-image manager | M08, M81 | Callable / maintenance | Compose · D10 groups, D06 schedule identity, D07 readiness and stopped replacement |
| T01 · Configuration compiler and authoring | M85 | Offline | Direct · normalize declarations and source IDs, refuse invalid or duplicate fields |
| T02 · Native compiler, packer and offline linker | M86 | Offline | Separate · D10 actual object, map and relocation verification |
| T03 · Resource and timing planner / deployment builder | M87 | Offline | Direct · assess every node and compose whole-plan proofs before emission |
| T04 · Workbench, editor and simulator | M88 | Offline | Separate · render diagnostics, replay and independently calibrate evidence |
| T05 · Test, probe and conformance tools | M89 | Offline | Separate · render diagnostics, replay and independently calibrate evidence |
