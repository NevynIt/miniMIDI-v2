# 07 · Binary module architecture and dependency plan

[Inventory](README.md) · [Functional catalogue](03-module-catalogue.md) · [Execution and timing](../architecture/08-module-execution-and-timing.md) · [Dependency and validation map](04-dependencies.md)

**Current proposed decomposition — 27 December 2026.** Five functional families, one native packaging mechanism. This is the implementation grouping for the current design; exact binary granularity, ABI and measured bounds are not frozen. The Engine is modular, even if several components eventually share one image. PC Tools are development units rather than embedded modules.

| Family | Capabilities | Development units |
| --- | ---: | ---: |
| Processing | 46 | 24 |
| Interaction | 12 | 11 |
| Libraries | 13 | 8 |
| Engine | 14 | 9 |
| PC Tools | 5 | 5 |
| Total | 90 | 57 |

The 90 stable M identifiers count primary functional ownership, not code objects. A hybrid's cooperating entry is described without double counting. Every selected runtime module uses the generic ABI/time/memory contract supplied by E02 or its host equivalent; boot-only code and source/static libraries need not import E02.

## Dependency and implementation rules

**Essential development:** pin shared contracts, schemas, ABI, typed memory views and deterministic PC fixtures. A contract double may satisfy a dependency during independent development. Every row below names its first specific fixture. **Optimal development:** reuse the corresponding pinned lab implementations/traces in the evidence column, integrate real providers after contract tests pass. No peripheral is required for basic portable tests.

**Essential runtime:** actual imported functions must resolve; required data must be ready and valid, but the provider can be a compatible implementation or an offline prepared asset. If a capability is conditional on a selected mode, resolve that requirement only for that mode. Every scheduled job needs a valid E02/host environment, declared workload, memory and timing admission. A shared source helper does not require a separate binary. Never make a standalone synth depend on a full rack, a player on a score editor, or a memory-loaded sampler on a filesystem.

**Optimal runtime:** optional cooperating components, alternative providers and feature integrations are not mandatory imports. A configured mode can turn an optional dependency into an essential one. Resolve selected dependency closure and provider lifetimes offline; link cycles are distinct from initialization cycles, recursive timing bounds and feedback delays.

**Modes:** PB = Per Block, RR = Round Robin. Callable entries have a bounded response time; queued operations may complete later. Startup/maintenance can occur with the affected performance stopped. A service requiring guaranteed cadence may need mandatory service time rather than ordinary RR. The mode shown is the intended entry mix, not automatic hard-real-time qualification.

**Placement:** all PB paths (including helper code, stack, constants and referenced working data) are SRAM-only on the initial MCU profile. RR/callable entries may use PSRAM/flash only within their synchronous bounds; otherwise delegate asynchronously. Context/direct linking are independent binding choices; mutable routes resolve once per block. Measure code, constants, data/BSS, stack, heap, per-voice state, shared dependencies and execution bounds before final package sizing.

Evidence links are historical provenance and reuse leads, not validation of proposed binaries. Exact Hxx peripherals, configuration and evidence remain in the full M catalogue.

## Catalogue by family

### Processing — 24 units / 46 capabilities

| Unit | Coverage | Entries | Essential runtime | Optimal or conditional runtime | Essential development fixture | Optimal development / evidence |
| --- | --- | --- | --- | --- | --- | --- |
| <a id="p01"></a> **P01 · MIDI transforms and event routing** | M14, M15, M16, M17, M18 | PB | Ordered MIDI windows, bounded events and note state | [L01](#l01) editable routes; [L02](#l02) parameters; [E04](#e04) identity | Split, merge, transpose, CC and release | [usbdev](05-evidence.md#usbdev), [patchbay](05-evidence.md#patchbay), [dsp](05-evidence.md#dsp) |
| <a id="p02"></a> **P02 · Timed MIDI generators** | M19, M35, M36 | PB | Event windows, bounded pending notes; musical position for beat mode | [P05](#p05) tempo; [P01](#p01) source helpers; [L02](#l02) values | Arp, delay, autonomous generation and overflow | [dsp](05-evidence.md#dsp), [p85](05-evidence.md#p85), [sequencer](05-evidence.md#sequencer) |
| <a id="p03"></a> **P03 · Audio mixer and conditioning** | M20, M22, M23 | PB | PCM channels, gains, bounded mix | [L01](#l01) sends/returns; [L02](#l02) values; [I04](#i04) meters | Known tones, ramp, saturation | [patchbay](05-evidence.md#patchbay), [crossing](05-evidence.md#crossing), [acoustic](05-evidence.md#acoustic) |
| <a id="p04"></a> **P04 · Modulation processors** | M24, M25, M26 | PB | Value/audio/event views and numeric state | [P05](#p05) tempo; [L02](#l02) values; [P01](#p01) transforms | LFO, slew, follower vectors | [dsp](05-evidence.md#dsp) |
| <a id="p05"></a> **P05 · Musical transport and sync** | M28, M29 | PB | Audio timeline, tempo; sync endpoint if selected | [L03](#l03) intents; [E06](#e06) distributed clock | Beat/frame conversion, seek, clock-loss | [sequencer](05-evidence.md#sequencer) |
| <a id="p06"></a> **P06 · Sequencer and automation player** | M30, M34, M37 | PB | Ready bounded event/automation windows, musical position in beat mode | [L04](#l04) editing; [P24](#p24) refill; [P12](#p12) drums | Max events/block, cursor, loop and cue replay | [sequencer](05-evidence.md#sequencer), [p85](05-evidence.md#p85) |
| <a id="p07"></a> **P07 · MIDI history and record tap** | M33 | PB | MIDI history, frame clock; bar metadata for Keep 8 | [L04](#l04) extraction/edit; [L08](#l08) persistence | Wrap, opening state, capture/replay | [sequencer](05-evidence.md#sequencer) |
| <a id="p08"></a> **P08 · Reference synth and voice primitives** | M50, M53, M54, M55 | PB | MIDI/values/PCM; bounded local voices, prepared SRAM table if used | [P13](#p13) pool; [L02](#l02) params; [P04](#p04) modulation; [P03](#p03) mix | Sample vectors, release, voice bounds | [dsp](05-evidence.md#dsp), [native](05-evidence.md#native) |
| <a id="p09"></a> **P09 · FM and phase-modulation synth** | M51 | PB | Bounded voices, SRAM math/oscillator/envelope helpers | [P13](#p13) pool; [P04](#p04) modulation; [L05](#l05) presets; [P08](#p08) source | Operator/phase/envelope vectors, compiled audit | [native](05-evidence.md#native) |
| <a id="p10"></a> **P10 · Additive, harmonic and formant synth** | M52 | PB | Bounded partial count, voice state, prepared tables | [P13](#p13); [L05](#l05); [P04](#p04); [P08](#p08) source | Spectral vectors, partial limit | [v1](05-evidence.md#v1) |
| <a id="p11"></a> **P11 · Sample and GM playback** | M56, M58 | PB | Ready SRAM samples/windows and bounded voices; [P24](#p24) only for streamed mode | [L05](#l05) bank; [L07](#l07) import; [P13](#p13); [P17](#p17) source | Zones, pitch, loop, release, underflow | [storage](05-evidence.md#storage) |
| <a id="p12"></a> **P12 · Drum instrument and kits** | M57 | PB | MIDI, bounded voices, prepared kit or synth defaults | [L05](#l05) kit; [P11](#p11) source; [P06](#p06) patterns; [P03](#p03) mix | Choke, trim, repeatable seeds | [crossing](05-evidence.md#crossing) |
| <a id="p13"></a> **P13 · Instrument rack and layered voice engine** | M49, M59 | PB | Compatible selected render providers; bounded per-voice state | [P08](#p08)/[P09](#p09)/[P11](#p11)/[P12](#p12) as selected; [L05](#l05); [P03](#p03) | Dummy provider, stealing, activation | [dsp](05-evidence.md#dsp) |
| <a id="p14"></a> **P14 · Delay and modulated delay effects** | M60, M62 | PB | PCM, preallocated qualified history, bounded interpolation | [P04](#p04) modulation; [P17](#p17) source; [L01](#l01) sends; [L02](#l02) wet/dry | Impulse, fractional delay, feedback | [tdm](05-evidence.md#tdm), [dsp](05-evidence.md#dsp) |
| <a id="p15"></a> **P15 · Reverb and spatial return** | M61 | PB | PCM, preallocated qualified state and filter/delay helpers | [L01](#l01) return; [P03](#p03) mix; [L02](#l02) params; source reuse | Impulse, decay, tails, memory | [dsp](05-evidence.md#dsp) |
| <a id="p16"></a> **P16 · Amplitude, nonlinear and dynamics effects** | M63, M64 | PB | PCM/value ports, bounded state and math | [P04](#p04) modulation; [L02](#l02) params; [P03](#p03) gain | Transfer curves, dynamics | [dsp](05-evidence.md#dsp) |
| <a id="p17"></a> **P17 · Resample and PCM conversion** | M65 | PB / Callable | Rate/format views, bounded ratios and input work | [P11](#p11)/[P14](#p14) source; [L07](#l07) offline conversion; HAL | PCM/rate/phase vectors | [storage](05-evidence.md#storage) |
| <a id="p18"></a> **P18 · Audio analysis and test signals** | M66 | PB / RR | PCM views, bounded analysis window and state | [E07](#e07) telemetry; [I04](#i04)/[I08](#i08) display; [T05](#t05) analysis | Bounded source, spectrum steps | [acoustic](05-evidence.md#acoustic) |
| <a id="p19"></a> **P19 · Legacy DSP-VM and interpreted MSP** | M68, M69 | PB if qualified | Prepared bytecode, bounded instructions/events/state | [P20](#p20) native alternative; [T02](#t02) tooling | Instruction/path bounds, parity | [dsp](05-evidence.md#dsp) |
| <a id="p20"></a> **P20 · Mixed-I/O native reference and extension SDK** | M70 | PB / RR / Callable | Typed ports, state, explicit imports and admission | [T02](#t02) compiler; [T05](#t05) tests; [E08](#e08) helpers | Generated module load/link and mixed-buffer fixture | [native](05-evidence.md#native) |
| <a id="p21"></a> **P21 · Audio capture and tape runtime** | M78, M79 | PB | PCM, bounded SRAM loop/staging; [P24](#p24) for disk-backed mode | [L08](#l08) takes; [P05](#p05) sync; [P03](#p03) mix | Record, loop, overdub and underrun | [storage](05-evidence.md#storage), [sequencer](05-evidence.md#sequencer) |
| <a id="p22"></a> **P22 · MIDI–CV/Gate mapping** | M84 | PB | MIDI/control/gate views, scale configuration | [P05](#p05) sync; [L02](#l02) params; [P01](#p01) release | 1 V/octave model, gate/release | [cv](05-evidence.md#cv) |
| <a id="p23"></a> **P23 · Network and MIDI Room coordinator** | M90 | RR | Communication, session identity, [L03](#l03) or compatible action provider | [L08](#l08) recovery; [E04](#e04); [I06](#i06); [E07](#e07) | Virtual peers, loss/reorder/reconnect | [network](05-evidence.md#network) |
| <a id="p24"></a> **P24 · Stream and prefetch manager** | M77 | RR / mandatory service | Async queues, source service, prepared SRAM windows; [L06](#l06) for named file access | [L05](#l05) metadata; PSRAM staging; [P11](#p11)/[P21](#p21)/[L04](#l04) consumers | Injected stalls, refill/drain, bounded lead | [storage](05-evidence.md#storage) |

### Interaction — 11 units / 12 capabilities

| Unit | Coverage | Entries | Essential runtime | Optimal or conditional runtime | Essential development fixture | Optimal development / evidence |
| --- | --- | --- | --- | --- | --- | --- |
| <a id="i01"></a> **I01 · APC Key 25 surface** | M39 | RR / PB if required | MIDI endpoints, profile, selected action handlers | [L03](#l03); [L01](#l01)/[L02](#l02); [P05](#p05)/[L04](#l04)/[L05](#l05); [I04](#i04); [E04](#e04) | Pad/knob/feedback, scoped release | [apc](05-evidence.md#apc) |
| <a id="i02"></a> **I02 · P85 Wrap and generic piano surface** | M40 | RR / PB if required | Key/pedal MIDI views, profile and output/action ports | [P01](#p01) split; [P02](#p02) arp; [P06](#p06)/[P12](#p12) rhythm; [L05](#l05); [I04](#i04) | Virtual 25–88 key/pedal traces | [p85](05-evidence.md#p85) |
| <a id="i03"></a> **I03 · Local panel and gesture surface** | M41 | RR | Normalized inputs, optional pixels, selected intent consumers | [L01](#l01)/[L02](#l02)/[L03](#l03); [I08](#i08)/[I04](#i04); [E09](#e09) | Button/encoder gestures, feedback | [surface](05-evidence.md#surface) |
| <a id="i04"></a> **I04 · Key Lights and pixel/LED feedback** | M42, M47 | RR | State/activity and pixel or MIDI output, geometry | [I01](#i01)/[I02](#i02); [P03](#p03) meters; [L03](#l03)/[P06](#p06) state | Golden surfaces, APC feedback | [apc](05-evidence.md#apc), [surface](05-evidence.md#surface) |
| <a id="i05"></a> **I05 · HID/XY modulation surface** | M43 | RR / PB as required | Normalized relative/absolute/contact events and value/MIDI output | [P04](#p04) smoothing; [L02](#l02); [I09](#i09) | Mouse, keyboard, touchpad, gamepad reset | [hid](05-evidence.md#hid) |
| <a id="i06"></a> **I06 · Web/desktop/mobile session surface** | M44 | RR | Local/remote communication, [L03](#l03) or compatible applied state | [P23](#p23) network; [L05](#l05)/[L08](#l08); [T04](#t04) | Two virtual clients, detach/reconnect | [browser](05-evidence.md#browser) |
| <a id="i07"></a> **I07 · LCD HAT surface** | M45 | RR | Normalized buttons/stick, RGB565, selected actions | [L03](#l03); [P06](#p06)/[L04](#l04); [L05](#l05); [I03](#i03) source | 240x240 golden frames and gestures | [hat](05-evidence.md#hat) |
| <a id="i08"></a> **I08 · OLED and text/status renderer** | M46 | RR | Monochrome surface, selected state and font data | [E07](#e07); [L05](#l05)/[L03](#l03); [I03](#i03); [E03](#e03) handoff | 128x64 pixel/packing | [surface](05-evidence.md#surface) |
| <a id="i09"></a> **I09 · Control Learn and gesture macros** | M48 | RR / Callable | Input/action records, value or action consumer | [L02](#l02)/[L03](#l03); [L08](#l08); [I11](#i11) Lua; [P04](#p04) helpers | Learn, mapping, ordered macro | [lua](05-evidence.md#lua) |
| <a id="i10"></a> **I10 · Library browser and mMedia surface** | M83 | RR | [L05](#l05) or compatible catalog, action/feedback | [L03](#l03); [L07](#l07); [L08](#l08); [I08](#i08)/[I06](#i06); [P11](#p11) audition | Selection, cancel, applied result | [storage](05-evidence.md#storage) |
| <a id="i11"></a> **I11 · Lua runtime and programmable console** | M72 | RR / Callable | Bounded interpreter step, heap/GC/native binding contract; RX/TX if console | [L06](#l06) scripts; [L01](#l01)/[L02](#l02)/[L03](#l03); [L05](#l05)/[E09](#e09); [E07](#e07) | Slice/GC/binding bound and unload | [lua](05-evidence.md#lua) |

### Libraries — 8 units / 13 capabilities

| Unit | Coverage | Entries | Essential runtime | Optimal or conditional runtime | Essential development fixture | Optimal development / evidence |
| --- | --- | --- | --- | --- | --- | --- |
| <a id="l01"></a> **L01 · Patchbay and graph-control library** | M13, M21 | Callable | Prepared binding/schedule views, allowed alternatives; [E02](#e02) publication | [E04](#e04) discovery; [P01](#p01)/[P03](#p03) actual merge/mix; [L03](#l03) | Live block binding, fanout, held-note policy | [patchbay](05-evidence.md#patchbay) |
| <a id="l02"></a> **L02 · Shared values and parameter library** | M27 | Callable | Typed bank, bounded updates, publication | [L03](#l03) state; [E06](#e06); [P04](#p04); [I09](#i09)/[I11](#i11) | Units, ranges, writer order | [dsp](05-evidence.md#dsp) |
| <a id="l03"></a> **L03 · Session and applied-state library** | M38 | Callable | Action registry, request/result, state revisions | [L01](#l01)/[L02](#l02); [P05](#p05)/[L04](#l04); [L05](#l05)/[L08](#l08); I surfaces; [P23](#p23) | Fake providers, revision and reconnect | [crossing](05-evidence.md#crossing) |
| <a id="l04"></a> **L04 · Sequencer manager and MIDI editing library** | M31, M32 | Callable | Score/scene/revision data, bounded edit steps and publication | [P06](#p06) player; [P07](#p07); [P05](#p05); [L06](#l06)/[L07](#l07)/[L08](#l08); [P24](#p24) | Future windows, edit/undo outside playback | [sequencer](05-evidence.md#sequencer) |
| <a id="l05"></a> **L05 · Asset, program and instrument library** | M71, M74 | Callable | Prepared resource/catalog identities; [L06](#l06) for path lookup only | [L07](#l07); [P24](#p24); [E09](#e09); [P13](#p13); [I10](#i10) | Selection, generation, missing media | [native](05-evidence.md#native), [storage](05-evidence.md#storage) |
| <a id="l06"></a> **L06 · VFS and object-store library** | M73 | Callable | Async request/completion contract, chosen HAL storage | [P24](#p24); [L05](#l05)/[L08](#l08) consumers; [E07](#e07) | Handle/range/lifetime, busy and failures | [storage](05-evidence.md#storage) |
| <a id="l07"></a> **L07 · Media import and file codecs** | M75, M76 | Callable / offline | Byte source/destination, prepared schema; [L06](#l06) for file-object mode | [P17](#p17) source; [L04](#l04)/[L05](#l05)/[L08](#l08); [T01](#t01)/[T03](#t03) | SF2/DS/WAV/MIDI subsets, incremental parse | [storage](05-evidence.md#storage) |
| <a id="l08"></a> **L08 · Project persistence, take management and recall** | M80, M82 | Callable | State/asset schema; [L06](#l06) for persistence; bounded steps/request | [L03](#l03); [L04](#l04)/[L05](#l05); [P21](#p21)/[P24](#p24); [E09](#e09); [L07](#l07) | Serialize, interrupted writes, recall | [crossing](05-evidence.md#crossing), [storage](05-evidence.md#storage) |

### Engine — 9 units / 14 capabilities

| Unit | Coverage | Entries | Essential runtime | Optimal or conditional runtime | Essential development fixture | Optimal development / evidence |
| --- | --- | --- | --- | --- | --- | --- |
| <a id="e01"></a> **E01 · Bootstrap and recovery** | M01 | Startup | ROM/OS entry, minimal boot HAL, reachable first image | [E03](#e03); [E07](#e07); [E02](#e02) entry | Fake boot/reset, invalid header | [boot](05-evidence.md#boot) |
| <a id="e02"></a> **E02 · Core runtime / kernel** | M02, M03, M04, M05, M06 | PB / Callable / startup | Boot, clock, arenas, prepared plan; no musical imports | [E07](#e07); [E04](#e04); [E06](#e06) | Independent loader, scheduler, arena, clock, async fixtures | [native](05-evidence.md#native), [architecture](05-evidence.md#architecture), [tdm](05-evidence.md#tdm), [storage](05-evidence.md#storage) |
| <a id="e03"></a> **E03 · Early UI / BIOS** | M07 | Startup | [E01](#e01), boot controls/pixels or serial fallback | [E09](#e09) selection; [E07](#e07) after handoff | Early feedback and release ownership | [boot](05-evidence.md#boot) |
| <a id="e04"></a> **E04 · Device and stack registry** | M09 | RR / Callable | HAL capability events or static list | [E05](#e05); [L01](#l01)/[L03](#l03); [E07](#e07) | Stable IDs, detach, duplicate/spacer | [stack](05-evidence.md#stack) |
| <a id="e05"></a> **E05 · Stack and compute deployment** | M10 | Callable / maintenance | Prepared node plan, management/SWD HAL if selected | [E04](#e04); [E06](#e06); [E09](#e09); [E07](#e07) | Virtual workers, physical halt/load/start separately | [stack](05-evidence.md#stack) |
| <a id="e06"></a> **E06 · TDM and remote buffer exchange** | M11 | Mandatory service / PB / Callable | Clock, arenas, channel map, TDM HAL or virtual wire | [E04](#e04)/[E05](#e05); [E07](#e07) | Frame identity, local copies, lead and stress | [tdm](05-evidence.md#tdm) |
| <a id="e07"></a> **E07 · Diagnostics and minimal console** | M12 | Callable / RR | Bounded counters/log queue, optional sink | Communication stream; [I11](#i11); [T05](#t05) | Overrun, log full, no blocking printing | [probe](05-evidence.md#probe) |
| <a id="e08"></a> **E08 · Numerical and native primitives** | M67 | Callable | None for static code; compatible ABI/lifetime when shared provider | Inline hot helpers or shared immutable SRAM table | Rounding, saturation, helper audit | [native](05-evidence.md#native) |
| <a id="e09"></a> **E09 · Performance and prepared-image manager** | M08, M81 | Callable / maintenance | [E02](#e02) loader, reachable prepared image; [L06](#l06) for file objects | [E04](#e04); [E05](#e05); [L05](#l05); [L08](#l08); [E03](#e03) | Select/stop/load/init/start and failure | [boot](05-evidence.md#boot), [architecture](05-evidence.md#architecture) |

### PC Tools — 5 units / 5 capabilities

| Unit | Coverage | Entries | Essential runtime | Optimal or conditional runtime | Essential development fixture | Optimal development / evidence |
| --- | --- | --- | --- | --- | --- | --- |
| <a id="t01"></a> **T01 · Configuration compiler and authoring** | M85 | Offline | Shared schemas and host tool runtime | [T02](#t02) metadata; [T03](#t03); [T04](#t04) | Parser/golden invalid-input | [legacy](05-evidence.md#legacy) |
| <a id="t02"></a> **T02 · Native compiler, packer and offline linker** | M86 | Offline | Target ABI/toolchain, object/package schema | [T01](#t01); [T03](#t03); [T05](#t05); optional Faust etc. | Relocations, sections, calls, workload bounds, actual target binary | [native](05-evidence.md#native) |
| <a id="t03"></a> **T03 · Resource and timing planner / deployment builder** | M87 | Offline | Validated descriptors, metadata, qualified timing model, linker interface | [T04](#t04) GUI; [T05](#t05) evidence; [E04](#e04) profile | Memory/bus/core/deadline/lead admission, per-node plans | [architecture](05-evidence.md#architecture) |
| <a id="t04"></a> **T04 · Workbench, editor and simulator** | M88 | Offline | Host/browser runtime, schemas, [E02](#e02) runner for playback; [T01](#t01)–[T03](#t03) for deployment | [I06](#i06); [L07](#l07); [T05](#t05) | Virtual HAL, profiles, graph, simulation | [browser](05-evidence.md#browser) |
| <a id="t05"></a> **T05 · Test, probe and conformance tools** | M89 | Offline | Fixture schema and relevant target artifacts; no full product prerequisite | [T02](#t02) emulation; [E07](#e07); [T03](#t03); assigned bench | Parity, instruction counts, timings and stress | [probe](05-evidence.md#probe) |

## Important runtime compositions

| Functionality | Preparation / control | Runtime execution |
| --- | --- | --- |
| Patchbay, audio and MIDI graph | L01 prepares permitted binding revision; E02 publishes it | Resolve pointers once per block; P01 merge/split and P03 mixing only when needed |
| Song, scenes, edits | L04 prepares sorted bounded event windows, optionally P24 refill | P06 reads next ready window; P05 supplies musical position; P07 captures history |
| Instrument selection and sample banks | L05/L07 select/prepare assets; P24 stages them | P08/P09/P11/P12/P13 render bounded voices |
| Tape and project persistence | L08 stores takes/state; P24 drains/fills | P21 operates on ready SRAM windows without waiting |
| Live interaction and parameters | I surfaces or I11 Lua call L01/L02/L03/L04/L05/L08 | Bounded publication; musical work in selected PB jobs |
| Deployment | T01–T03 compile, place, link and admit; E09 requests stopped transition | E01/E02/E05 apply explicit plan, initialize and start |
| Network session | P23 services communication, L03 applies ordered intents | Local musical paths continue with their own schedule |

## First vertical slice, then independent expansion

The first target is a native PC runner and virtual HAL covering the five endpoint families: communication (MIDI and serial bytes), audio, normalized controls, pixels and storage. Establish shared ABI, 32-frame clock, arenas, request/completion, timing model and prepared plans before requiring complete downstream implementations.

1. E02's loader, scheduler, arena, clock and async services are separately testable components. E01/E07 and T01/T02/T03/T05 supply minimum bootstrap, diagnostics, package/plan fixtures and validation. E08 supplies necessary numeric helpers.
2. Select P08 reference synth (PB), P24 stream/prefetch (RR), L01 binding library (Callable) and I03 panel (Interaction). Add L02 or fixture as needed. T04 hosts the simulator/workbench. Use artificial fixed bounds and injected overruns to test admission, deferral and publication. Qualify actual timing before strict deployment.
3. Add P01/P03/P04 for split/merge/mix/modulation; P05/P06/P07 with L04 for clock, sequencing/history; P09/P11/P12/P21 with L05/L06/L07/L08/P24 for banks, streaming and recording. No complete UI or storage subsystem is a prerequisite for each memory-backed algorithm.
4. Add selected surfaces, network, richer effects, E04/E05/E06 distributed profiles and target adapters. Cross-build and emulate early; physical qualification includes SRAM paths, IRQ/DMA/bus interference and service deadlines.

## Complete primary-ownership crosswalk

Every M01–M90 appears exactly once. Earlier standalone C/F labels referred to control/configuration proposals, not active families or required binaries. Their responsibilities now live in P23/P24, I11, L01–L08 and E09.

| Capability ID | Functional capability | Current primary unit | Family |
| --- | --- | --- | --- |
| M01 | Bootstrap and recovery | [E01](#e01) | Engine |
| M02 | Prepared image loader and context initializer | [E02](#e02) | Engine |
| M03 | Runtime scheduler and execution contexts | [E02](#e02) | Engine |
| M04 | Arena and buffer contract runtime | [E02](#e02) | Engine |
| M05 | Audio timeline and synchronization | [E02](#e02) | Engine |
| M06 | Asynchronous service interface | [E02](#e02) | Engine |
| M07 | Early UI / BIOS | [E03](#e03) | Engine |
| M08 | Performance Manager / deployment dispatcher | [E09](#e09) | Engine |
| M09 | Stack/device discovery and capability registry | [E04](#e04) | Engine |
| M10 | Stack commissioning and compute deployment | [E05](#e05) | Engine |
| M11 | TDM message / remote endpoint codec | [E06](#e06) | Engine |
| M12 | Diagnostics / logging / console commands | [E07](#e07) | Engine |
| M13 | Patchbay — MIDI and audio graph | [L01](#l01) | Libraries |
| M14 | MIDI event normalization, byte/packet adapter and bridge | [P01](#p01) | Processing |
| M15 | Channel map, split, layer and key zones | [P01](#p01) | Processing |
| M16 | Note lifecycle and controller state | [P01](#p01) | Processing |
| M17 | Scale, transpose, chord and harmonizer | [P01](#p01) | Processing |
| M18 | MIDI message filter, CC remap and curves | [P01](#p01) | Processing |
| M19 | Autonomous MIDI generator and mixed event processor | [P02](#p02) | Processing |
| M20 | Audio graph and mixer | [P03](#p03) | Processing |
| M21 | Insert, send, return and effect-chain composition | [L01](#l01) | Libraries |
| M22 | Gain, pan, balance, master and trim | [P03](#p03) | Processing |
| M23 | Meter, mute, monitor and output conditioning | [P03](#p03) | Processing |
| M24 | LFO, pulse, envelope and free-running modulation sources | [P04](#p04) | Processing |
| M25 | Modulation mapping, curves, smoothing and slew | [P04](#p04) | Processing |
| M26 | Audio envelope follower and audio-to-MIDI/gate | [P04](#p04) | Processing |
| M27 | Shared Values / parameter bank / register service | [L02](#l02) | Libraries |
| M28 | Transport and musical clock | [P05](#p05) | Processing |
| M29 | External MIDI clock / CV sync conversion | [P05](#p05) | Processing |
| M30 | Sequencer event scheduler and cue engine | [P06](#p06) | Processing |
| M31 | Pattern, clip, step and scene arranger | [L04](#l04) | Libraries |
| M32 | MIDI record, edit, overdub and undo | [L04](#l04) | Libraries |
| M33 | Retrospective MIDI Memory / Keep 8 | [P07](#p07) | Processing |
| M34 | Automation lanes and direct timed control | [P06](#p06) | Processing |
| M35 | Arpeggiator and note pattern generator | [P02](#p02) | Processing |
| M36 | Timed MIDI echo / delay and repeat | [P02](#p02) | Processing |
| M37 | Metronome, rhythm and drum-loop sequencer | [P06](#p06) | Processing |
| M38 | Session and applied-state service | [L03](#l03) | Libraries |
| M39 | APC Key 25 / mk2 musical surface | [I01](#i01) | Interaction |
| M40 | P85 Wrap and generic MIDI piano surface | [I02](#i02) | Interaction |
| M41 | Local panel surface / button and encoder gestures | [I03](#i03) | Interaction |
| M42 | Key Lights, palette and visual feedback projection | [I04](#i04) | Interaction |
| M43 | HID-to-modulation / keyboard, mouse, touchpad and gamepad mapper | [I05](#i05) | Interaction |
| M44 | Web/desktop/mobile surface and remote session adapter | [I06](#i06) | Interaction |
| M45 | LCD HAT portable controller/renderer | [I07](#i07) | Interaction |
| M46 | OLED and text/status renderer | [I08](#i08) | Interaction |
| M47 | LED matrix/strip/status renderer | [I04](#i04) | Interaction |
| M48 | Control Learn, macro, reusable mappings and gesture recall | [I09](#i09) | Interaction |
| M49 | Instrument rack, slots and voice allocation | [P13](#p13) | Processing |
| M50 | Basic oscillator and wavetable library | [P08](#p08) | Processing |
| M51 | FM / phase-modulation instruments | [P09](#p09) | Processing |
| M52 | Additive / harmonic / inharmonic / formant synthesis | [P10](#p10) | Processing |
| M53 | Subtractive / basic reference synth | [P08](#p08) | Processing |
| M54 | Envelope and dynamics-of-voice primitives | [P08](#p08) | Processing |
| M55 | Filter library / RBJ biquad / IIR / one-pole | [P08](#p08) | Processing |
| M56 | Sample playback and streaming sampler | [P11](#p11) | Processing |
| M57 | Drum instrument and kits | [P12](#p12) | Processing |
| M58 | General MIDI / external bank player | [P11](#p11) | Processing |
| M59 | Hybrid and layered instruments | [P13](#p13) | Processing |
| M60 | Delay / echo / feedback and loop-history DSP | [P14](#p14) | Processing |
| M61 | Reverb / room and return processor | [P15](#p15) | Processing |
| M62 | Chorus, flanger and modulated delay family | [P14](#p14) | Processing |
| M63 | Tremolo, vibrato, amplitude/ring and phase modulation | [P16](#p16) | Processing |
| M64 | Drive, distortion, waveshaping and optional dynamics | [P16](#p16) | Processing |
| M65 | Sample rate / phase interpolation and conversion | [P17](#p17) | Processing |
| M66 | Audio analysis and test signals | [P18](#p18) | Processing |
| M67 | Numerical primitives and shared native kernels | [E08](#e08) | Engine |
| M68 | Optional DSP-VM interpreter and existing assembler semantics | [P19](#p19) | Processing |
| M69 | Programmable MIDI Signal Processing (MSP) | [P19](#p19) | Processing |
| M70 | Mixed audio/MIDI/automation native programs | [P20](#p20) | Processing |
| M71 | Native program library and instrument selection | [L05](#l05) | Libraries |
| M72 | Lua runtime, bindings, temporary console and pack helpers | [I11](#i11) | Interaction |
| M73 | VFS / object-store portable service | [L06](#l06) | Libraries |
| M74 | Asset catalog and instrument library | [L05](#l05) | Libraries |
| M75 | SoundFont / Decent Sampler metadata and preparation | [L07](#l07) | Libraries |
| M76 | WAV / PCM and MIDI file codecs, import/export | [L07](#l07) | Libraries |
| M77 | Stream service, prefetch and sampler cache policy | [P24](#p24) | Processing |
| M78 | Audio recorder and capture tap | [P21](#p21) | Processing |
| M79 | Tape looper, print, overdub, undo and replay | [P21](#p21) | Processing |
| M80 | Project serialization and exchange | [L08](#l08) | Libraries |
| M81 | Patch/package reader and prepared plan loader service | [E09](#e09) | Engine |
| M82 | Save As, Use at boot, recall and recovery | [L08](#l08) | Libraries |
| M83 | Library browser / mMedia and program selection UI | [I10](#i10) | Interaction |
| M84 | MIDI–CV/Gate and clock mapping | [P22](#p22) | Processing |
| M85 | Computer configuration compiler / parser / package authoring | [T01](#t01) | PC Tools |
| M86 | Native compiler, packer and offline linker | [T02](#t02) | PC Tools |
| M87 | Global resource planner and deployment builder | [T03](#t03) | PC Tools |
| M88 | Computer workbench, editor, visualizers and simulator | [T04](#t04) | PC Tools |
| M89 | Probe/diagnostic host tools and test fixtures | [T05](#t05) | PC Tools |
| M90 | Network session / MIDI Room coordinator | [P23](#p23) | Processing |

## Qualification and further reading

See [execution and timing](../architecture/08-module-execution-and-timing.md), [native modules](../architecture/03-native-modules-and-linking.md), [storage](../architecture/04-storage-and-streaming.md), [Workbench](../architecture/05-build-and-deployment.md), [validation](../architecture/07-evidence-and-validation.md), [platforms](01-platforms.md) and [HAL families](06-hal-device-families.md). Research leads including ELF, Arm ABI, GNU linker, MicroPython, Zephyr LLEXT, udynlink, Contiki, Faust, Cmajor, Heavy and OWL/OpenWare are in the [source register](../architecture/sources.md). Package boundaries and fixture choices are proposed; manifests, code sizes, valid WCET bounds and core service schedules remain to be implemented/qualified.
