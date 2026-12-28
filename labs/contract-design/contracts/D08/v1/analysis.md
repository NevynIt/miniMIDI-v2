# D08 · Interaction evidence and decisions

Research cutoff 2026-12-27. Primary 44a4d643fb7c59792fadbe4094432e64857e9ff4. Followed 75 predecessor commits by git show from the [four approved inputs](handoff.json), comparing the final headers. Reuse D02 ordered windows and attachment identity, D04R inclusive callable accounting, D05 physical normalization and pixel storage, D06 admission and D07 candidate lifetime. No earlier approval changes.

## Agreed baseline

Read firmware/architecture 01, 02, 08 and inventory 03/07 against history c2d6f01b, e67adad3 and 3a51b721. Interaction normally runs RR, with admitted PB work for due changes. Each mutable instance has one owner. A small headless control must work without a display or browser. See DSP-VM ADRs 0004 and 0023 on local parameters and shared ordered values. The physical UI does not own musical truth.

docs/one-minimidi.md (history 8cd05282 and 5229c4c0), Patchbay ADR 0002, orchestration ADRs 0002/0003 and Sequencer ADR 0002 settle the apparent release conflict. Keep the original gesture through remapping on the side that still distinguishes it. A cable switch has no destination memory. An omitted literal release remains omitted. The R03 jump-to-nine trace lets the pad ring until Panic. Preserve committed events on Stop. Panic must remain engaged through repairs until Resume. The [guide](README.md) specifies these integration obligations. D08 is not a transport, voice engine or Panic driver.

## Prior evidence

Rows refer to the read-only Firmware/Rnnn source, REVISION, README and available evidence or golden traces. Observations here are archive inspection unless identified as new probe results in [acceptance](acceptance.md). Revision prefixes identify producers.

| Evidence | Observed behavior and consequence |
|---|---|
| v1 [exec_asm.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp), [mod_USB_MIDI.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_MIDI.cpp) | Global buffer indexing motivates prepared direct references. Empty USB MIDI hooks provide no evidence for session safety. |
| R210 control.c 93ae95b3, R211 pixel.c 7480455c | Stale reports, calibration, contacts, dedup and a 25-event release burst. Pixel tests cover conversion and tile refusal. Reuse D05, avoid second event and color encodings. |
| R216 bios.c 99066890, R217 registry.c 9b30454c, R218 diag.c 53add00a | 1320-byte boot work and 16-byte old guard are fixture sizes. Retry blocked after release. Child removal precedes board removal. A blocked console dropped records without changing the block. Keep minimal boot guard, drain children and isolate logs. |
| R220 panel.c 4e6c42b1, R221 lights.c 4a8f2c3d, R222 oled.c 0d556d74 | Bounce, tie order, rollover, two panels and captured modifier/page. Physical vs sounding projections differ. Cursor motion dirtied two OLED pages. Keep debouncing, palettes and tile caching local. |
| R223 binding.c 57e0a81d | Across 4953 blocks the two sink choices agreed. Taking a snapshot before or after a cable cut changed which notes stayed sounding. Commit the entire prepared choice at one cut without injecting releases. |
| R224 values.c bc47de2f and R05 sweep | At frame 24 last writer decides 1209 vs 3928. Bank tests cover rollback, units and schema. Preserve ordered direct writes and validated whole-bank replacement. R224 counts identical batches as writes. D08 revision instead describes a changed applied state as in R240. Use sequence for attempts. |
| R239 mapper.c 1a9a844f, R260 mapping.c 66564b93 | HID relative, absolute, contact and MIDI changes differ. Pickup around 41 and macro stale/refused steps show why scaling, pickup and multi-step retry need local policy. |
| R240 action.c f6f72303 | Clamp 127 to 100. A competing edit at the old revision loses. Full queue does not consume sequence. Replay exercises the stale peer after reconnect. Keep these behaviors without a two-seat ceiling or action registry. |
| R256 apc.c ae4d0a1a, R257 replay.cpp 41f29b75 | R256 tested 129 releases and lamp retry. R257 isolates matching C4 on two cables and includes zero pedals. Do not equate release backlog with a single 51-event D02 window. Preserve target and reserve multiple bounded drains where admitted. |
| R258 surface.c 2f7194ca, R268 room.c 27a6f4a1 | Independent pages, reconnect and malformed packets. Packet 2 applied 77 before late packet 1. Reject stale generations and duplicate sequences. Lossy absolute refreshes differ from ordered press/release delivery. |
| R259 hat.cpp 48daae02 | Held step 2 survives cursor move to 3. Refusal and 40 native/WASM states exercise snapshot and display separation. |
| R263 catalog.c d93f4071, R272 library.c bb730e37 | Partial preset preparation, missing assets and audition differ from selection. Keep the applied program pinned until all dependencies pass. |
| R243 playback and R262 editor | Destination-only jump, tail before wrap, stale draft and too-early publication. Preserve explicit score events. Bound preparation separately and swap only the ready index. |
| R282 slice.c d1620168, R283 lanes.c d4924d9e, R284 schedule.c 35452106 | R282 synthetic panel, busy second edit, next block selection and feedback pixel. R283 transformed release retains key 60 on rule change. Strict timing remained unqualified in R284. A serial host trace proves neither concurrent visibility nor hardware headroom. |

Also compared labs/virtual-rig R167 room, R178 applied views and R182 two seats. Monitor mute must preserve edits and transport. Across browser/WASM, x86, mobile, Linux/Pi Zero and both Pico families replay the same action order and applied snapshots. Include cold start without peripherals, attach while playing, dual views, 4→5 and 8→9 follow, held edits at wrap, disconnect, refused load, repair during Panic, Resume and stopped recovery. Physical device equivalence remains open.

## Proposed separation and costs

* A local tagged int16 register avoids a revision, queue, float conversion and universal lookup. For a chord of simultaneous values, validate a private typed candidate first. Publish only one complete state. Keep firmware-specific clamps and mapping curves in the provider. Preserve writer order in the scheduled call sequence. Log provenance separately when needed.
* Edits is optional for competing writers. Compare one revision per coherent state. This can reject independent fields together. Split domains only if they never need an atomic joint change. A prepared intent is an absolute command or an explicitly defined operation. Outside loss-tolerant settings require reliable ordered delivery, gap handling and resynchronization before submit. Authorization and schema checks precede admission. Use a single owner and endpoint registry with no duplicate ID or parallel Peer for one domain.
* D04R Queue fits asynchronous work with distinct dispatch, worker completion and polling. A synchronous boundary edit has no outstanding worker. A circular FIFO needs one slot access at either end and returns a receipt immediately. No scans, dynamic allocation or result pool. Price one erased D02 access check per submission and another on dispatch. The small state copy supports refusal after tentative writes. For large graphs commit a prepared index instead. Apply no device effects from the reducer.
* Budget worst simultaneous producers including navigation repeats, release cleanup and feedback backpressure. For Depth D and a guaranteed K positive steps per boundary, a newly accepted tail can require ceil(D/K) serviced boundaries. Include any skipped service opportunities and transport delay. Depth four with one step cannot promise next-tick service to all four. Reserve separate immediate capacity for Panic, critical edits and release traffic. At 48 kHz one 32-frame interval is 2/3 ms. Include submit, candidate copy, comparison, actual reducer, publication, IRQ and D06 guard in the proper domains using D04R inclusive bounds. Never rely on spare RR time.
* D07 Revision governs validated object pointers. It cannot alone order requests or identify a stale controller. Avoid address-based wire identity. A remote observer needs a coherent owner snapshot, domain, schema, epoch, session generation and revision. Accept newer matching snapshots only, reset on trusted reconnect and reread after lost replies. D08 supplies serialized read access. Transport framing, replication and synchronized mailboxes remain outside it.

## External comparison

Accessed 2026-12-27. [LV2 Patch](https://lv2plug.in/ns/ext/patch) distinguishes property requests from state exchange. Use that distinction while keeping typed prepared records instead of RDF messages. [RFC 9110 §13.1.1](https://www.rfc-editor.org/rfc/rfc9110.html#section-13.1.1) describes conditional updates to avoid lost writes. D08 compares the expected revision at dispatch and separately validates the attachment. No HTTP dependency. [JUCE AudioProcessorValueTreeState](https://docs.juce.com/master/classjuce_1_1AudioProcessorValueTreeState.html) connects parameters and UI attachments. For these small domains use explicit local references and projections instead of importing a parameter tree. No framework, external code or assets adopted. R240's MIT fixture supplies expected data by reference only. The probes implement the comparison independently.

## Inventory

The following inspection covers each development unit and its primary capability IDs. Direct tests cover the common primitives. Hardware, complete surface policies and all target adapters remain separate.

| Unit | Capabilities | Application of D08 or separate owner |
|---|---|---|
| P01 · MIDI transforms and event routing | M14, M15, M16, M17, M18 | Capture transformed releases before merging, keep cable policy separate |
| P02 · Timed MIDI generators | M19, M35, M36 | Own pending echoes, arpeggio gates and Stop behavior |
| P03 · Audio mixer and conditioning | M20, M22, M23 | Apply mute and gain without losing edits |
| P04 · Modulation processors | M24, M25, M26 | Read due values, publish derived controls |
| P05 · Musical transport and sync | M28, M29 | Own applied clock, jump and phase |
| P06 · Sequencer and automation player | M30, M34, M37 | Schedule automation at ordered offsets, expose applied cursor |
| P07 · MIDI history and record tap | M33 | Record actual routed input and original timing |
| P08 · Reference synth and voice primitives | M50, M53, M54, M55 | Read bounded envelope and filter settings |
| P09 · FM and phase-modulation synth | M51 | Project applied program and ratio |
| P10 · Additive, harmonic and formant synth | M52 | Publish coherent partial sets by index |
| P11 · Sample and GM playback | M56, M58 | Pin zone generations and expose readiness |
| P12 · Drum instrument and kits | M57 | Capture kit mapping, let processor own choke |
| P13 · Instrument rack and layered voice engine | M49, M59 | Select complete prepared layers, preserve held voices |
| P14 · Delay and modulated delay effects | M60, M62 | Read applied delay, keep history in D01 |
| P15 · Reverb and spatial return | M61 | Read send and return values |
| P16 · Amplitude, nonlinear and dynamics effects | M63, M64 | Apply direct depth and drive controls |
| P17 · Resample and PCM conversion | M65 | Validate rate choice, own filter phase |
| P18 · Audio analysis and test signals | M66 | Expose bounded meter snapshot |
| P19 · Legacy DSP-VM and interpreted MSP | M68, M69 | Share ordered typed register values with verified code |
| P20 · Mixed-I/O native reference and extension SDK | M70 | Bind prepared parameters without a UI registry |
| P21 · Audio capture and tape runtime | M78, M79 | Capture arm and stop requests, publish drained takes separately |
| P22 · MIDI–CV/Gate mapping | M84 | Retain identifiable gate releases |
| P23 · Network and MIDI Room coordinator | M90 | Validate network sequence, epoch, loss and refresh |
| P24 · Stream and prefetch manager | M77 | Publish readiness, keep stream operations in D07 |
| I01 · APC Key 25 surface | M39 | Separate APC control, musical ports and applied lamps |
| I02 · P85 Wrap and generic piano surface | M40 | Keep remembered profiles and independent release slots |
| I03 · Local panel and gesture surface | M41 | Use normalized D05 events, capture modifier and target |
| I04 · Key Lights and pixel/LED feedback | M42, M47 | Project physical or sounding state deliberately |
| I05 · HID/XY modulation surface | M43 | Map absolute, relative and contact input |
| I06 · Web/desktop/mobile session surface | M44 | Keep local pages separate from authoritative state |
| I07 · LCD HAT surface | M45 | Retain held edit across LCD changes |
| I08 · OLED and text/status renderer | M46 | Render dirty OLED pages from stable snapshots |
| I09 · Control Learn and gesture macros | M48 | Implement pickup, unit checking and ordered macro retry |
| I10 · Library browser and mMedia surface | M83 | Separate search, audition and applied selection |
| I11 · Lua runtime and programmable console | M72 | Issue intents without making deadlines script dependent |
| L01 · Patchbay and graph-control library | M13, M21 | Apply prepared wiring at the next admitted tick |
| L02 · Shared values and parameter library | M27 | Direct tagged values and ordered bank commit |
| L03 · Session and applied-state library | M38 | Versioned edit owner and receipts |
| L04 · Sequencer manager and MIDI editing library | M31, M32 | Publish prepared score after validation |
| L05 · Asset, program and instrument library | M71, M74 | Resolve target and hold old assignment through activation |
| L06 · VFS and object-store library | M73 | Own storage handles and generations |
| L07 · Media import and file codecs | M75, M76 | Validate units and imports before selection |
| L08 · Project persistence, take management and recall | M80, M82 | Persist applied snapshots only |
| E01 · Bootstrap and recovery | M01 | Own boot lifecycle and explicit recovery |
| E02 · Core runtime / kernel | M02, M03, M04, M05, M06 | Supply ordered boundary and protected control service |
| E03 · Early UI / BIOS | M07 | Take startup allocation once |
| E04 · Device and stack registry | M09 | Own unique IDs, attachment generations and cascade removal |
| E05 · Stack and compute deployment | M10 | Coordinate remote plan changes |
| E06 · TDM and remote buffer exchange | M11 | Transport synchronized copies and frame mapping |
| E07 · Diagnostics and minimal console | M12 | Report losses without blocking control |
| E08 · Numerical and native primitives | M67 | Supply fixed-point scaling primitives |
| E09 · Performance and prepared-image manager | M08, M81 | Activate complete plans at a controlled boundary |
| T01 · Configuration compiler and authoring | M85 | Compile schemas, unit conversions and mappings |
| T02 · Native compiler, packer and offline linker | M86 | Bind exact reducers and check linked closure |
| T03 · Resource and timing planner / deployment builder | M87 | Budget queues, release bursts and refresh deadlines |
| T04 · Workbench, editor and simulator | M88 | Show pending and applied states separately |
| T05 · Test, probe and conformance tools | M89 | Replay races and compare applied traces |

## Circuit compatibility

Keep unrestricted, Tracks and Rhythm mappings in prepared consumers. A held edit captures the original part, pattern, step and parameter, even across a chained launch. Edits before the cut affect the new revision. Later changes wait for the next legal boundary. Preserve microtiming across offsets 31 and 0, fixed decision draws, same-frame automation order, choke, missing flips, sustained independent Tracks chords and stale release protection. Keep applied program generations pinned while readers finish. V08 must compare local and lead-compensated remote events, controls, audio and teardown. No format switch or Lua deadline dependency in D08. Import, preservation of unknown bytes and restricted export previews remain separate.
