# D04 · Research and decisions · 2026-12-27

**Requirements.** Primary e9ee8740, campaign PLAN D04, D05 and Circuit assessment, docs/one-minimidi.md, firmware/architecture 01–08 (especially 03, 04 and 08) and inventory 01–07. History e67adad3 → 3a51b721 establishes shared memory HAL and timing. D01-final 52edc411c59def4a91b763007897953d77e2560d and D03-final 97419a954cade4b9f8aa5806aba9b61fa43fff51 compared with local headers and both review chains followed through D02. Preserve D01 ownership and D03 coupling. Status encoding and examples are proposed only.

## Evidence matrix

Observations from primary history and corresponding Firmware bundles R204–284 at report snapshot b24cc980418aaf04cda4b92ff6c2e797a6c0dfd2. Round IDs refer to bundle REVISION and SHA256SUMS. Source and trace inspection only. No provider reruns. Internal v2 and R215 carry MIT notices. No external code imported.

| Case and users | Evidence and limits | Proposal and alternative |
|---|---|---|
| Binding E02 E08 T02 | v1 0554c951f9e52ea1ed30e5dffdb40c7ba37192d5 src/module.h virtual command methods, mod_Lua.cpp pack/unpack, mod_SD.cpp ownership notes. R204 include/fw.h test callable takes one word. R213 globals, R234 direct/context placements and R236 loading. | Use typed C exports when shared, local inlining otherwise. A one-word command dispatcher loses extent and type information. Never infer bounded Lua or filesystem work from a short wrapper. |
| Numeric P03 P04 P17 E08 | R208 e559e604 numeric208.h and evidence 2377 vectors and 65536 Q15 round trips. R230 6cad0aa5 pcm.c pack/unpack, linear interpolation, separate ratio.c setup and step sweep. R250/R265 nested providers. | Fix size where known. Charge per-element arithmetic and nested helpers. Avoid indirect service lookup per sample. Example Q31 widening is a separate exact projection. |
| Parameters L02 P04 I09 | DSP-VM ADRs 0004 and 0023 distinguish local latest value from event history. R224 bc47de2f values.c checks schema, frame/order and revision exhaustion. replay.txt matches 20 revisions. | Direct single-owner reads and scheduled edits, whole revision across cores. No per-write queue on the same core. Do not recover automation history from a scalar. |
| Routing L01 L03 E02 | Patchbay ADR 0002, R223 57e0a81d binding.c pending choice and boundary snapshot, evidence covers 4953 blocks and stale timing. R225 coupled output refusal. | Prevalidated choice, bounded submit, boundary recheck and coherent publication. No graph building in PB. Already accepted traffic stays downstream. |
| Session L03 I01–11 | R240 f6f72303 action.c and golden.csv distinguish queued, stale, duplicate, busy, offline and applied. R256 feedback retry, R257 detach, R260 learn, R261 offline Lua busy closes command. | Do not display acceptance as application. Preserve operation-specific applied revision and diagnostics. Deduplication and peer identity stay with the owner. |
| Queue E02 L06 P24 | R215 c8a64a4b async215.c, check.c, golden.csv delay 0 mode 0 shows no visible bytes at frame 64, 64 ready at 96, stale finish after reuse at 128. evidence covers 75 scenarios including cancellation, out-of-order finish and 2048-byte span. | Reserve a terminal result before acceptance. Keep distinct busy and pending. Fold observation and retirement into terminal collection for copied results or returned caller storage. No universal staging copy or fixed four-slot limit. |
| Catalog L05 I10 P11 P13 | R263 d93f4071 catalog.c, trace.csv partial supply before activation, generation/serial/ID and one supersedable pending selection. R272 30 native/WASM steps. R247 readiness withdrawal. | Lookup may be direct for resident fixed slots. A deferred lookup of prepared metadata does not transfer PCM ownership. Superseding a selection suppresses application but must still drain old work. |
| VFS L06 L08 P24 | R238 e39d6110 storage238.h session changes and guarded reads. R264 22bc5116 vfs264.c and golden.csv asynchronous replacement, 124 scenarios including failed flush, blocked reuse and handle exhaustion. R273 87821a0d restart traces, 321 prefixes and 400 stalled polls. | Pin generation through completion. Return exact ranges, separate flush durability from write success. Never release on removal alone. No automatic replay of a partially effective write. |
| Editing L04 L07 L08 | R241 import prepares media offline. R262 e6b9e482 edit.h and evidence show 68 R92 events, concurrent reads, cancellation and 97-call bound. R255 activation management. | Separate bounded step duration from entire edit, commit a prepared revision once. Keep decoding, structural validation and persistence off PB. |
| Streaming P21 P24 HAL | R269 9f814435 prime, withheld ACK and five wraps, R275 outstanding IRQ, R276 non-audio composite, R277 host held, R279 simultaneous physical read/write held, R284 corrected mixed end exceeds PB cost. | One range submission, independent progress and later observation. No 19-turn or per-cell assumption. Preload or reject strict dependency without service guarantees. |
| Timing T03 T05 | R214 sparse RR and concurrent refusal, R252 unbounded edges rejected and M33 hook mismatch, R270 synthetic only, R271 masked linked Pulse, R282 edit boundaries and overrun. | Audit actual linked call paths, include worst failure and helper costs. No cycle guarantee from instruction counts or uncontented physical runs. |
| Tracks and Rhythm P06 P11 P12 L05 L07 | R187–190 preservation, R191–196 playback including R192 39bc8fc2 selected scene, R197 first forward pattern only, R198–203 audition and archive. R200 548fea90b6 labs/usb-descriptors/r200/README.md synthetic exact cuts and missing flip. | Reuse prepared slot, parameter, conversion and lookup paths. No format switch in ABI. Distinguish known absence, late delivery and capacity refusal. Neither device fidelity nor general conversion established. |

## Simplicity and timing

D04 adds five compile-time words, zero structs, service entries or mandatory per-instance bytes. Done and pending cover completion and live ownership. Busy permits later admission without a ticket. Invalid rejects bad input or stale identity without retiring anything. Failed releases a matched terminal loan without a usable result. Conflating those last two risks premature reuse. Success of an infallible direct function needs no status test. A synchronous semantic negative such as a known absent slot can be a valid typed value. A fallible synchronous operation must resolve refusal before mutation. Defer externally fallible side effects to the terminal protocol. These quantities are source estimates.

R215 separately polls then retires a borrowed queue pointer. In this proposal collect a copied result or return control of caller-owned pinned storage. Never expose a pointer into a recycled queue slot. If a reader needs storage after collection, transfer a separately reserved D01 lifetime before returning it. No universal retain operation. One outstanding operation on a dedicated lane can use implicit identity. The illustrative 12-byte ticket buys explicit correlation for concurrent requests, not a mandated wire format. Two independent ticket values occupy 24 payload bytes excluding descriptors, result capacity and alignment. D05 should reuse the status meanings and specify its own range, direction, actual progress, device ordering and failure detail without another queue layer.

The planner resolves typed provider closure, versions, target calling convention, layouts, initialization dependencies and permitted contexts before activation. Link cycles are possible. Unsatisfied initialization cycles and recursive live execution are rejected. Charge one shared provider image plus each context, buffers, pinned generations, completion slots and peak stack. Direct calls avoid table lookup. A prepared Engine table remains available for versioned replaceable imports. Bound indirect target sets and all failure paths. Reject missing providers or unproved PB placement. Include MCU SRAM code, tables, stack, helpers and working ranges transitively. Maintenance covers unbounded scans, blocking media, installation, parsing and unqualified scripting.

For each caller sum local work and maximum multiplicity times inclusive callee bounds along feasible paths. Include queue access, synchronization, result checks and publication. Count independently scheduled worker cost on its own lane and IRQ/bus interference once. End-to-end time includes admission delay, jobs ahead, transfer, publication and observation. The README bound starts after acceptance, assumes FIFO, bounded per-item work, no unbounded worker wait and guaranteed observation of each outstanding ticket. With two jobs and gaps 2 and 3, 2×2+3=7 blocks (about 4.67 ms at 48 kHz). Not a service promise. Also bound drain and last conflicting reuse or quarantine. R215 busy head means free total capacity alone cannot establish progress.

## External comparison

Consulted 2026-12-27. Primary documentation, concepts only, no code, tables or licensed artifacts copied.

* [Arm CMSIS-DSP Q15 conversions](https://arm-software.github.io/CMSIS-DSP/main/group__q15__to__x.html) demonstrates typed vector source, destination and element count with Q31 scaling. Fix 32 in the example and specify multiplication mathematically to avoid relying on signed negative shifts in C++17. No CMSIS dependency or timing inference.
* [Zephyr RTIO](https://docs.zephyrproject.org/latest/services/rtio/index.html) separates submission and completion and preserves operation correlation. Reuse that separation without importing chains, callbacks or a universal request object.
* [libuv 1.x request lifecycle](https://docs.libuv.org/en/v1.x/request.html) illustrates asynchronous cancellation and continued request lifetime. Use confirmed retirement under D01. No event-loop or callback requirement.

## Replay and open limits

On Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3 compare parameter order, conversion extrema, route stale/revision outcomes, missing assets, saturation, delayed completion, cancellation, stale finish and removal without premature reuse. V04 owns range progress, V06 script bounds, V07 interference and V08 composition. For both Circuit profiles compare PC/WASM exact PCM and cuts, missing flip, held B, stale releases, Tracks chord, chained 31/32 transition with fixed play/skip draws, automation and explicit choke. Compare prepared remote and local actions after lead compensation. Record bounds, misses and teardown. Check untouched round trip, scoped edit preserving unknowns and cancelled loss preview. No target execution, device or latency qualification.

## Inventory crosswalk

Inventory 07 supplies the unit and capability set. Rows distinguish direct consumers from adjacent work outside the call boundary.

| Unit | Coverage | Callable role |
|---|---|---|
| P01 · MIDI transforms and event routing | M14, M15, M16, M17, M18 | Reserve transform outputs and read mappings |
| P02 · Timed MIDI generators | M19, M35, M36 | Read timing and schedule bounded sends |
| P03 · Audio mixer and conditioning | M20, M22, M23 | Gain reads and numeric helpers |
| P04 · Modulation processors | M24, M25, M26 | Parameter and modulation writes |
| P05 · Musical transport and sync | M28, M29 | Bounded transport queries |
| P06 · Sequencer and automation player | M30, M34, M37 | Read prepared scene and due actions |
| P07 · MIDI history and record tap | M33 | Capture and submit bounded edits |
| P08 · Reference synth and voice primitives | M50, M53, M54, M55 | Inline oscillator arithmetic |
| P09 · FM and phase-modulation synth | M51 | Operator and parameter helpers |
| P10 · Additive, harmonic and formant synth | M52 | Partial and table lookups |
| P11 · Sample and GM playback | M56, M58 | Prepared slot and ready range access |
| P12 · Drum instrument and kits | M57 | Kit lookup, choke and trigger group |
| P13 · Instrument rack and layered voice engine | M49, M59 | Select pinned programs and dispatch kernels |
| P14 · Delay and modulated delay effects | M60, M62 | Interpolation and bounded taps |
| P15 · Reverb and spatial return | M61 | Nested delay helpers |
| P16 · Amplitude, nonlinear and dynamics effects | M63, M64 | Dynamics and gain arithmetic |
| P17 · Resample and PCM conversion | M65 | Fixed PCM format conversion |
| P18 · Audio analysis and test signals | M66 | Meter steps on pinned snapshots |
| P19 · Legacy DSP-VM and interpreted MSP | M68, M69 | Qualified VM imports only |
| P20 · Mixed-I/O native reference and extension SDK | M70 | Mixed send and audio preflight |
| P21 · Audio capture and tape runtime | M78, M79 | Submit take buffers and observe progress |
| P22 · MIDI–CV/Gate mapping | M84 | Read tuning and apply timed controls |
| P23 · Network and MIDI Room coordinator | M90 | Correlate requests across delayed peers |
| P24 · Stream and prefetch manager | M77 | Prime and submit ranges, observe readiness |
| I01 · APC Key 25 surface | M39 | Queue actions and applied feedback |
| I02 · P85 Wrap and generic piano surface | M40 | Scoped key and pedal actions |
| I03 · Local panel and gesture surface | M41 | Gesture submit |
| I04 · Key Lights and pixel/LED feedback | M42, M47 | Bounded LED handoff |
| I05 · HID/XY modulation surface | M43 | Parameter edits from HID |
| I06 · Web/desktop/mobile session surface | M44 | Session requests and revisions |
| I07 · LCD HAT surface | M45 | Submit display spans |
| I08 · OLED and text/status renderer | M46 | Read coherent status |
| I09 · Control Learn and gesture macros | M48 | Bounded learn and macro calls |
| I10 · Library browser and mMedia surface | M83 | Search pages and audition tickets |
| I11 · Lua runtime and programmable console | M72 | Qualified native bindings, offline otherwise |
| L01 · Patchbay and graph-control library | M13, M21 | Prepared route request and boundary |
| L02 · Shared values and parameter library | M27 | Typed get/set and snapshot |
| L03 · Session and applied-state library | M38 | Session admission and applied results |
| L04 · Sequencer manager and MIDI editing library | M31, M32 | Edit steps and score publication |
| L05 · Asset, program and instrument library | M71, M74 | Catalog lookup and pinning |
| L06 · VFS and object-store library | M73 | Object handles, read, write and flush |
| L07 · Media import and file codecs | M75, M76 | Offline decode and bounded conversion |
| L08 · Project persistence, take management and recall | M80, M82 | Recall, save and durable commit |
| E01 · Bootstrap and recovery | M01 | Stopped bootstrap only |
| E02 · Core runtime / kernel | M02, M03, M04, M05, M06 | Bind providers and order service |
| E03 · Early UI / BIOS | M07 | Startup calls outside PB |
| E04 · Device and stack registry | M09 | Check endpoint session and capabilities |
| E05 · Stack and compute deployment | M10 | Deployment outside live callback |
| E06 · TDM and remote buffer exchange | M11 | Effective-frame bank visibility |
| E07 · Diagnostics and minimal console | M12 | Bounded counters and reports |
| E08 · Numerical and native primitives | M67 | Inline or shared numeric providers |
| E09 · Performance and prepared-image manager | M08, M81 | Prepare and retire active image |
| T01 · Configuration compiler and authoring | M85 | Declare typed calls and features |
| T02 · Native compiler, packer and offline linker | M86 | Resolve provider closure and symbols |
| T03 · Resource and timing planner / deployment builder | M87 | Admit inclusive cost and service gaps |
| T04 · Workbench, editor and simulator | M88 | Simulate timing and results |
| T05 · Test, probe and conformance tools | M89 | Check traces and fault outcomes |
