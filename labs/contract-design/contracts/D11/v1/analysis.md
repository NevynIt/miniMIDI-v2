# D11 · Configuration evidence and decisions

Research cutoff 2026-12-27. Primary a9f8fc492a3702d73e0d271a95cd532a38b2d4fa, firmware/architecture 05–08, inventory 03 and 07 at the architecture baseline 3a51b721. Followed [the handoffs](handoff.json) with git show through 102 predecessor commits and checked D01–D10 final header identity including D03R and D04R. Preserve earlier package and ABI research at D10/v1/analysis.md, b350d55a2446a46ff994912aef7ccf63e755eaa6. Only D06 and D10 and their include chains enter this header. D07 and D08 constrain readiness, applied state, identity and retirement.

## Decisions and alternatives

Architecture 05 separates board, memory, package, installed catalogue, deployment and performance. A valid edit may require a new placement and audit without changing the reusable package. Architecture 06 allows native tools until browser toolchains catch up. Use one pointer-free file vocabulary, normalize into borrowed views independently on each host and return a small first-error record. Embedding the prior JavaScript fixture would tie the API to named nodes. A general constraint solver could explore more layouts but would need policy to trade away user choices. Check explicit assignments. Offer proposed changes separately.

Architecture 07 separates linked size, host replay, emulator and physical evidence. Architecture 08 fixes cooperative 32-frame PB and RR contracts. Verify projected costs offline before actual function addresses exist. D06 owns final typed preparation and dispatch. Its private entry tables cannot describe an unlinked graph or name the offending source row. Reuse its period, D10 provider rules and the same rotation arithmetic. Never run this checker on the audio thread. Prefer indexed rows with checked ranges over per-pin maps, runtime allocators and variant-specific code. Pairwise scans trade host work for no allocation. Limit input sizes in the front end before processing large untrusted files.

## Source and failure matrix

R paths below refer to Firmware evidence exports at the listed revision prefixes. Node checks were repeated locally. Other archived traces are inspection evidence.

| Evidence | Decision and boundary |
|---|---|
| v1 [App.cpp at 0554c951](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/App.cpp) Init_c0 reads hw_config and sets CPU clock, replacing missing or mismatched configuration | Make board revision and clock explicit. No implicit fallback for a strict plan |
| labs/orchestration/docs/adr/0004 and 0011, labs/dsp-vm/docs/adr/0019 | Separate install from selection. Voice sharing is explicit policy. Resolve symbolic buffers before playback. D10 moves linking offline and D08 retains mutable boundary views |
| R212 76a8d8e7 compiler.mjs and check.mjs | Two targets round-trip. Rejected duplicate schema, wrong frames, unsupported resources and out-of-range values. Keep strict parsing and deterministic order. Drop fixed model list |
| R213 5da3a0b6 r213/pack.py, R234 0f82d7eb linker.py and evidence.txt | Reusable object, distinct ISA and placement. Context AABB and immutable AAAA require different routing assumptions. Require actual selected artifact identity |
| R253 30307e95 allocator.mjs and test.mjs | Fixed claims first. GPIO, PIO, DMA, SRAM collisions, missing provider, exact fit and short allocation replayed. A blanket dependency-cycle refusal would reject valid D10 link cycles. Validate activation order separately |
| R252 6dde7bde audit.py and README | Unknown indirect calls, recursion, excess events and flash access are rejection evidence. M33 offsets +a2, +f8 and +fa unvisited and hook behavior at +96 limit coverage. Watchdog or maximum counts cannot establish a calibrated bound |
| R270 abce1275 prepare.mjs, admission.mjs, inputs.json and test.mjs | Recomputed R234 digests. Both synthetic passes expressly unqualified. 53000 PB and 23000 RR include helper multiplicity. Lead 136 passed and 135 failed. Core 1 reserve 80001 exceeded period. Drop the two-core restriction and global longest rotation where only one core supplies a service |
| R274 a40d70e7 planner.mjs and evidence.txt | Alpha and Delta each replayed AAAA and AABB. A changed decision was refused. Preserve invalidation on edit and exact bytes. Remove fixed panel, voice and sink names |
| R282 d1620168 prepare.py, slice.c and evidence.txt | 95 edit boundaries and a returning overrun preserving PCM. Model recovery independently of valid-plan admission. No real-time guarantee from a native/WASM match |
| Architecture 08, R16 and R35 timing history | Eight voices took 614 versus 982 microseconds for distinct memory arrangements under competing DMA in an earlier build. Keep PB closure in internal SRAM. Never reuse that timing across CPU, code, bus or workload revisions |

The listed v2 Firmware exports carry MIT notices. This design reuses approved header interfaces. No experiment implementation, old ABI, third-party source or assets are copied. v1 informs behavior only.

## External comparison · accessed 2026-12-27

* [JSON Schema validation draft 2020-12](https://json-schema.org/draft/2020-12/json-schema-validation), draft-bhutton-json-schema-validation-01. Use structural assertions and field limits for editor guidance. Cross-owner overlap, aggregate cost and proof identity still need semantic checks. IETF Trust document terms, reference only.
* [Zephyr devicetree syntax](https://docs.zephyrproject.org/latest/build/dts/intro-syntax-structure.html), moving latest documentation. Named nodes and addressed resources inform board normalization. A hardware tree alone does not model changing musical graphs, concurrent service or timing. No parser or bindings imported. Documentation license not relied upon.
* [RFC 8785](https://www.rfc-editor.org/rfc/rfc8785.html), June 2020, IETF Trust terms. Reject duplicate properties before parsing and use a defined canonical serialization when indexing normalized records. Hash original artifacts as bytes. Never canonicalize opaque musical data. No JCS implementation or conformance claim.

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
