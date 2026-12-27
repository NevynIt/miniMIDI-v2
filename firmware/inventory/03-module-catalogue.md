# 03 · Portable and native module catalogue

[Inventory](README.md) · [HAL](02-hal-catalogue.md) · [Dependencies and tests](04-dependencies.md) · [Evidence](05-evidence.md)

## Module identity, deployment and platform rules

All device-facing dependencies use the [five HAL device contracts](06-hal-device-families.md): communication streams (ordered MIDI windows and separate generic byte RX/TX), audio rings, normalized controls, pixel surfaces and asynchronous storage. In particular, APC-specific lamp protocol encoding belongs to its MIDI adapter; musical feedback projection remains portable. The [current package plan](07-binary-module-plan.md) maps these 90 stable capabilities to Processing, Interaction, Libraries, Engine and PC Tools. These catalogue section headings are functional navigation, not separate execution contracts.

The inventory is a list of functional capabilities, **not a requirement to make one independent binary for each row**. A portable implementation may bundle related algorithms, expose library functions, or use one package with several entry points. Multiple instrument instances can share code and tables. This preserves the existing small-kernel measurements rather than duplicating DSP code for every preset.

The four workstreams remain [Shared Architecture, Portable Engine, Native Modules and Platform HAL](../architecture/01-system-and-targets.md). The kernel implements a small set of generic resident mechanisms; most engine features and extensions are optional native packages. Board-specific I/O is HAL; no portable module needs GPIO numbers or USB register access. All full planning and linking happen on the computer.

Each row identifies its function/semantic interface, configuration (resource and musical parameters), prerequisites and target execution class. Status P/F/B/D/N describes earlier evidence, not the maturity of a new implementation. The exact ABI/field encodings are **not frozen**.

| Class | Browser WASM | Native PC | Linux headless | RP2040 | RP2350 ARM | Dedicated boards / workers | Android / ESP32-S3 / RISC-V |
| --- | --- | --- | --- | --- | --- | --- | --- |
| K — resident mechanism | WASM-equivalent loader/dispatch harness | native host equivalent | native loader/service | small startup/kernel | small startup/kernel | only required mechanisms per node | equivalent backend, separate ABI |
| U — portable optional runtime capability | native WASM build using simulated or real-permitted HAL | native C++ build with real/virtual adapters | same C++ build with ALSA/files or headless fixtures | native M0+ package if budget fits | native M33 package if budget fits | selected local package; remote interaction through TDM buffers/requests | recompile native Android or distinct Xtensa/RISC-V backend once supported |
| S — optional system/stack service | model/bridge | native model/bridge | model/physical adapter if wired | implemented when board has required transport | same | selected controller/node only | model/qualified adapter |
| T — computer tool | browser workbench/worker when implemented | native CLI/workbench | offline tool/CLI or remote host | not normally carried | not normally carried | only consume its generated artifacts | optional host UI/CLI, not firmware requirement |

For combinations, e.g. U/T, keep shared algorithm/format code portable but allow richer tooling on the computer. M43 can run on a MCU with real HID host or on the browser using a virtual XY pad: the musical mapping is the same. M45 renders a real HAT on a qualified Linux/MCU adapter and simulated pixels elsewhere. On a headless target, local display modules may be omitted and the same session state remains available to other selected controls.

Native direct-linked vs context-linked is a build/placement profile, not a feature classification. Per Block entries require internal SRAM for their complete code/data paths on the baseline MCU profile. Mutable ports use RAM views resolved once per block; invariant references may be direct-linked. Context-linked SRAM is valid for Per Block; external memory is reserved for qualified non-Per-Block work or explicit staging. Source portability does not imply identical executable bytes, timing, memory capacity or every feature fitted. Use explicit C-callable lifecycle, per-entry Per Block/RR/Callable or maintenance declarations and inclusive timing bounds; no required RTTI/exceptions/dynamic global constructors. [Current timing contract](../architecture/08-module-execution-and-timing.md). [Native module contract](../architecture/03-native-modules-and-linking.md).

**Runtime vs deployment:** activating or selecting a prepared instrument, route, preset or pattern is normal runtime control. Allowed mutable route views are published coherently at block boundaries, without changing code. Loading new executable code, changing a direct binding, moving a provider or changing the memory profile is a stopped performance transition. Earlier live-loader experiments are evidence, not a new hot-relinking requirement. Lua is optional: configure offline by default; when selected, load the runtime as a native module, keep scripts outside the DSP sample loop, explicitly stop workspaces/jobs and release its memory on deactivation. If the Lua implementation or its library is installed as immutable XIP code, release RAM state/context without requiring flash erasure.

## Inventory

### Resident mechanisms and system services

| ID and capability | Function / semantic interface | Configuration | Dependencies and related HAL | Target class | Evidence |
| --- | --- | --- | --- | --- | --- |
| **M01 · Bootstrap and recovery** | Boot, capabilities, serial commissioning; initialize essential HAL; report/reset | board/boot profile, recovery mode, resident ranges | H01,H09,H26,H27,H36,H62 | K | D/P · [Source group](05-evidence.md#boot) |
| **M02 · Prepared image loader and context initializer** | COPY/ZERO/BIND/INIT/CONNECT/START operations, result; code range and state lifetime | plan identity, ABI, section destinations, source, start epoch | M01,M04,M05,H39,H40 | K | D/F/P · [Source group](05-evidence.md#native) |
| **M03 · Runtime scheduler and execution contexts** | dispatch prepared jobs; timestamped control handoffs; counters | local order, core/context, job cadence and activation, frame lead | M02,M05,H02,H03 | K | D/F · [Source group](05-evidence.md#architecture) |
| **M04 · Arena and buffer contract runtime** | static and circular view calculation, region initialization/recycle, shared data publication | precomputed bases, capacity/masks, block/format, history/future, initial values | H12,H40,M05 | K/U | P/F · [Source group](05-evidence.md#tdm) |
| **M05 · Audio timeline and synchronization** | local audio frame/epoch, block reference and timed start | clock source, frame rate, block size, TDM synchronization | H02,H21 | K | P/F · [Source group](05-evidence.md#tdm) |
| **M06 · Asynchronous service interface** | publish/consume request-completion, generation/lifetime, status; not a blocking I/O wrapper | queue region, ownership, capacity, completion identity, service budget | M04,M05,H39,H40 | K/U | D/F · [Source group](05-evidence.md#storage) |
| **M07 · Early UI / BIOS** | boot status, buttons/diagnostic/performance selection, handoff to main UI | available early input/output, menu, headless fallback; retire working state | M01,H41,H45,H47,H48,H27 | K | D · [Source group](05-evidence.md#boot) |
| **M08 · Performance Manager / deployment dispatcher** | select saved plan, coordinate stopped load, readiness/start of nodes | plan and catalog IDs, startup preference, affected nodes, start frame | M02,M06,M09,M10,M82 | U | D/F · [Source group](05-evidence.md#boot) |
| **M09 · Stack/device discovery and capability registry** | enumerate logical endpoints from HAL, assign identities; publish attach/detach | physical path, VID/PID/serial, slot/height, instance, generation, remembered match | H23,H60,H61,M38 | U | P/F/D · [Source group](05-evidence.md#stack) |
| **M10 · Stack commissioning and compute deployment** | apply prepared writer and peripheral assignments, command node reset/load/start; no full planner | board role, topology, slot plan, image/transport list, SWD node targets | M08,M09,H21,H62,H63 | U/S | P/D · [Source group](05-evidence.md#stack) |
| **M11 · TDM message / remote endpoint codec** | encode/decode typed timed audio/MIDI/control records and local buffer copies | channel IDs, lane/slot, payload types, effective frame, peer/epoch, lead | H21,H22,M04,M05 | U/S | P/F · [Source group](05-evidence.md#tdm) |
| **M12 · Diagnostics / logging / console commands** | filtered status records, counters, diagnostic sinks; CLI commands without Lua | levels, sources, sink map, queue, timestamp, rate, diagnostics flags | H64,M03 | U | P/D · [Source group](05-evidence.md#probe) |

### Routing, event processing, mixing and modulation

| ID and capability | Function / semantic interface | Configuration | Dependencies and related HAL | Target class | Evidence |
| --- | --- | --- | --- | --- | --- |
| **M13 · Patchbay — MIDI and audio graph** | discover compatible ports, select/enable prepared paths; MIDI event and mono PCM routing; graph state | port bindings, channel maps, effect chain/return IDs, default slot/System route, activation | M04,M09,M14,M20,M38 | U | P/F · [Source group](05-evidence.md#patchbay) |
| **M14 · MIDI event normalization, byte/packet adapter and bridge** | ordered short messages, running status for serial, typed event windows, MIDI thru, detach release; preserve source before merge | port/cable, channel policy, format, clock mapping, queue, supported SysEx separately | H24,H25,H53,M04,M05 | U | P/F · [Source group](05-evidence.md#usbdev) |
| **M15 · Channel map, split, layer and key zones** | one-to-many MIDI routing, source/destination channels, zone/velocity mapping | channel masks, output channel, key range, velocity/transpose, overlapping zones | M13,M14 | U | P/F · [Source group](05-evidence.md#patchbay) |
| **M16 · Note lifecycle and controller state** | held notes/pedals, retriggers, scoped releases, panic/reset, applied controller state | source/port scope, voice/held limits, sustain policy, release mapping | M14,M13,M49 | U | P/F · [Source group](05-evidence.md#patchbay) |
| **M17 · Scale, transpose, chord and harmonizer** | transform notes, preserve original/release pairing; Harmony output; chord counts | intervals, scale/key, range, transpose, duplicate-note behavior | M14,M16 | U | F · [Source group](05-evidence.md#dsp) |
| **M18 · MIDI message filter, CC remap and curves** | filter/transform MIDI short events, CC/pitch/pressure/program conversion | message types/channel, CC IDs, curves, pass/drop/replace, window grouping | M14,M27 | U | F · [Source group](05-evidence.md#dsp) |
| **M19 · Autonomous MIDI generator and mixed event processor** | generate timed notes/CC even with empty input, combine MIDI/audio and shared values | rate, trigger, event output, window, gate, activation behavior | M04,M05,M14,M24,M26 | U | F · [Source group](05-evidence.md#dsp) |
| **M20 · Audio graph and mixer** | route mono PCM channels, stereo as paired paths; combine and expose dry/wet outputs | input/output map, mix law, gains, stereo mapping, block offsets, saturation | M04,M13,M22 | U | P/F · [Source group](05-evidence.md#patchbay) |
| **M21 · Insert, send, return and effect-chain composition** | ordered source/sink chains, one shared return, dry tap, explicit fan-out and feedback delays | chain order, send/return gain, bypass, wet/dry, delay/latency, route IDs | M13,M20,M60,M61 | U | F · [Source group](05-evidence.md#patchbay) |
| **M22 · Gain, pan, balance, master and trim** | sample/block gain, per-part and per-drum trim, master and stereo fold | gain units, pan law, balance, trim, ramps, saturation | M04,M20 | U | P/F · [Source group](05-evidence.md#crossing) |
| **M23 · Meter, mute, monitor and output conditioning** | peak/RMS/clip counters, monitor mute distinct from processing, defined output limiting/fold | meter time, channel, mute/ramp, level/ceiling, tap point | M04,M20,M22,H15 | U | P/F · [Source group](05-evidence.md#acoustic) |
| **M24 · LFO, pulse, envelope and free-running modulation sources** | control/audio-rate value generation, independent of external ports; timed CC output via M19 | frequency/tempo sync, waveform, phase, depth, offset, reset/Stop policy | M04,M05,M27,M50,M54 | U | F · [Source group](05-evidence.md#dsp) |
| **M25 · Modulation mapping, curves, smoothing and slew** | scale/offset/curve/quantize/smooth/interpolate to control or audio buffers | range, bipolar/unipolar, deadzone, smoothing time, output rate, source/target | M04,M27 | U | F/N · [Source group](05-evidence.md#dsp) |
| **M26 · Audio envelope follower and audio-to-MIDI/gate** | derive levels/triggers from mic/audio, envelope/threshold/hold, emit notes/CC or gates | attack/release, thresholds/hysteresis, pitch source, gate rules | M04,M14,M24 | U | F · [Source group](05-evidence.md#dsp) |
| **M27 · Shared Values / parameter bank / register service** | named static registers and timed value events; apply/report latest accepted state; publish complete remote banks | type/units/range, writer order, effective frame, rate, shared region binding | M04,M05,M11 | U | F · [Source group](05-evidence.md#dsp) |

### Musical timing, sequencing and live generation

| ID and capability | Function / semantic interface | Configuration | Dependencies and related HAL | Target class | Evidence |
| --- | --- | --- | --- | --- | --- |
| **M28 · Transport and musical clock** | tempo, meter, Start/Stop/Continue/seek, beat/tick position independent of audio frame clock | tempo/meter, quantization, start epoch, jump policy, master/follower | M05,M14 | U | P/F · [Source group](05-evidence.md#sequencer) |
| **M29 · External MIDI clock / CV sync conversion** | MIDI clock, Start/Stop/Continue and gate/clock pulses into musical timing; transmit sync | clock source, PPQN, clock-loss policy, input/output route, pulse width | M28,M14,H55 | U | F/D · [Source group](05-evidence.md#sequencer) |
| **M30 · Sequencer event scheduler and cue engine** | ordered notes, releases, controller and direct control cues at exact frames; schedule edits/scene requests | tracks, event lists, tempo, loop positions, cue semantics, target bindings | M28,M13,M27 | U | P/F · [Source group](05-evidence.md#sequencer) |
| **M31 · Pattern, clip, step and scene arranger** | patterns/lanes, scene order, repeat lengths, queued launches, 4-row/32-step projection | track/clip count, step division, scene lengths, launch quantization, follow | M30,M28 | U | F · [Source group](05-evidence.md#sequencer) |
| **M32 · MIDI record, edit, overdub and undo** | record routed input with original time/velocity/release, edit events, commit/undo take | input route, quantization optional, recording trigger (grid/free first loop), membership, length | M30,M13,M16 | U | P/F · [Source group](05-evidence.md#sequencer) |
| **M33 · Retrospective MIDI Memory / Keep 8** | continuous history capture, recover complete bars with opening state, replay/edit take | history allocation, retained bars, source IDs, boundary/invalidity, replay mapping | M04,M28,M30,M32 | U | F · [Source group](05-evidence.md#sequencer) |
| **M34 · Automation lanes and direct timed control** | record/play control curves, parameter changes, direct calls vs routed MIDI, applied value feedback | curve interpolation, units, timing, priority/order, target ID, cue behavior | M27,M28,M30 | U | F · [Source group](05-evidence.md#sequencer) |
| **M35 · Arpeggiator and note pattern generator** | held-chord traversal, live notes without running song, gate/release timing | pattern up/down/bounce/octaves/custom, rate, gate, latch, swing, destination | M16,M28,M30 | U | F · [Source group](05-evidence.md#p85) |
| **M36 · Timed MIDI echo / delay and repeat** | schedule delayed copies and releases, multiple taps, keep timing at handoff | delay frames/beats, repeat count, velocity/gate, route, Stop policy | M14,M28,M30 | U | F · [Source group](05-evidence.md#sequencer) |
| **M37 · Metronome, rhythm and drum-loop sequencer** | click, accents, meter layers, loop/record drum patterns and free/independent periods | tempo, signature(s), accents, beat count, drum pattern, independent phase | M28,M30,M32,M57 | U | F · [Source group](05-evidence.md#p85) |

### Control surfaces and input mapping

| ID and capability | Function / semantic interface | Configuration | Dependencies and related HAL | Target class | Evidence |
| --- | --- | --- | --- | --- | --- |
| **M38 · Session and applied-state service** | typed requests, revisions/results, state snapshots and projections, reconnect without replaying commands | session owner, client IDs, capabilities, revisions, intent IDs, scope; local view vs shared state | M09,M13,M27,M30 | U | P/F · [Source group](05-evidence.md#crossing) |
| **M39 · APC Key 25 / mk2 musical surface** | interpret separate key/panel cables, 40 pads, knobs, modifiers, pages and transport; palette/RGB feedback | model/profile, cable role, bank/slot map, relative knobs, page/action map, held ownership | H49,M38,M42,M13,M30 | U | P/F · [Source group](05-evidence.md#apc) |
| **M40 · P85 Wrap and generic MIDI piano surface** | 25–88 key profiles, 0–3 pedals, hand split, modifier/command chart, 24 presets, playable middle, scale/arp/drums | key range/start, split, pedal modes, profile match, lower/upper, 24 presets, LED optional | H50,M15,M17,M35,M37,M42,M38 | U | F · [Source group](05-evidence.md#p85) |
| **M41 · Local panel surface / button and encoder gestures** | raw edges/counts to gestures, navigation, modifier, press/hold/repeat; apply actions and feedback | bank map, debounce policy boundary, long/short/tap timing, bindings, local view | H41,H42,H43,H44,M38 | U | D/F · [Source group](05-evidence.md#surface) |
| **M42 · Key Lights, palette and visual feedback projection** | map keys/notes/slots/steps/drum colors to RGB strip/matrix/APC feedback; independent instances | key geometry/range, orientation, palette, layered policy, brightness request, panel role | H47,H49,M38,M39,M40 | U | P/F · [Source group](05-evidence.md#apc) |
| **M43 · HID-to-modulation / keyboard, mouse, touchpad and gamepad mapper** | map normalized control input to pitch bend, CC, notes, gates, shared values or interpolated modulation; contact release | axis mode relative/absolute, range, scaling, curve, deadzone, smoothing, origin/hold/reset, channel/CC, output type, gestures | H30–H34,M14,M25,M27 | U | N · [Source group](05-evidence.md#hid) |
| **M44 · Web/desktop/mobile surface and remote session adapter** | same actions/projections over local/native or remote connection; independent navigation | client/instance, control mapping, display preferences, permission/connection profile | H51,H58,M38 | U | F/P · [Source group](05-evidence.md#browser) |
| **M45 · LCD HAT portable controller/renderer** | K1 sound, K2 transport, K3 Panic, stick note/channel/navigation/step editing; RGB565 views | HAT control map, local page, viewport, channel, follow/stopped cursor | H44,H46,M38,M30 | U | F/B · [Source group](05-evidence.md#hat) |
| **M46 · OLED and text/status renderer** | display selected applied state, library cursor, diagnostics, boot/main UI distinct | font/geometry, page, text layout, refresh/coalescing, display instance | H45,M38,M12 | U | P/F/D · [Source group](05-evidence.md#surface) |
| **M47 · LED matrix/strip/status renderer** | 8×8 patterns, meters, note colors, animations and feedback frames | geometry, palette, mapping, refresh, layer composition, brightness request | H47,H48,M23,M42 | U | D/F · [Source group](05-evidence.md#surface) |
| **M48 · Control Learn, macro, reusable mappings and gesture recall** | bind knob/gesture to parameters, capture/recall ordered macros vs snapshots, report applied result | source ID, target, curve, takeover, macro ordering, stored mapping/recall | M25,M27,M38,M72 | U | F · [Source group](05-evidence.md#lua) |

### Instruments, DSP and numerical building blocks

| ID and capability | Function / semantic interface | Configuration | Dependencies and related HAL | Target class | Evidence |
| --- | --- | --- | --- | --- | --- |
| **M49 · Instrument rack, slots and voice allocation** | activate prepared instruments, shared/fixed/hybrid voices, note/pedal lifecycle, tails and stealing | slot count, program identity, min/max voices, priority/steal, state/voice size, activation | M16,M13,M04 | U | P/F · [Source group](05-evidence.md#dsp) |
| **M50 · Basic oscillator and wavetable library** | sine, triangle, saw, pulse/square, noise; phase/lookup/interpolation; shared tables | sample rate, phase/frequency, waveform/table binding, interpolation, amplitude, seed | M04,M27 | U | P/F · [Source group](05-evidence.md#dsp) |
| **M51 · FM / phase-modulation instruments** | 2-operator and 6-operator algorithms, operator feedback, shared native kernels; factory timbres | operator ratios/levels/envelopes, algorithm, pitch/velocity/mod, wavetable, voices | M49,M50,M54,M67 | U | P/F · [Source group](05-evidence.md#native) |
| **M52 · Additive / harmonic / inharmonic / formant synthesis** | compose partials/oscillators, spectrum and formant control (historical research scope) | partial ratios/levels/phases, spectral envelope, polyphony, modulation | M49,M50,M54 | U | D · [Source group](05-evidence.md#v1) |
| **M53 · Subtractive / basic reference synth** | oscillators, ADSR, filter and modulation; default built-in sound without sample library | osc mix, tuning, envelope, filter type/cutoff/Q, velocity, voice count | M49,M50,M54,M55 | U | P/F/D · [Source group](05-evidence.md#dsp) |
| **M54 · Envelope and dynamics-of-voice primitives** | attack/decay/sustain/release, curves, per-voice envelope state, gate/retrigger | times/levels, shape, rate, retrigger, release | M04,M05 | U | P/F · [Source group](05-evidence.md#native) |
| **M55 · Filter library / RBJ biquad / IIR / one-pole** | audio filters, control smoothing; per-voice or shared filter state | type, cutoff, Q, gain, coefficient update/ramp, sample rate | M04,M67 | U | F/D · [Source group](05-evidence.md#dsp) |
| **M56 · Sample playback and streaming sampler** | indexed sample regions, PCM16/24 source conversion, velocity/keys, loops, tails, interpolation, cached reads | asset/zone, root key, transpose, loop/release, format/rate, cache/voice state | M49,M65,M74,M76,M77 | U | P/F · [Source group](05-evidence.md#storage) |
| **M57 · Drum instrument and kits** | sampled short hits and synthesized percussion; GM percussion mapping, seed/pitch dive, trims | note-to-hit, choke/voice policy as supported, velocity, bank/kit, level/trim | M49,M50,M54,M56,M22 | U | P/F · [Source group](05-evidence.md#crossing) |
| **M58 · General MIDI / external bank player** | instrument choice, bank/program, sample-zone and preset mapping; full bank may exceed embedded storage | bank/preset IDs, GM channel defaults, selected formats/zones, capacities | M49,M56,M74,M75 | U | F/P · [Source group](05-evidence.md#storage) |
| **M59 · Hybrid and layered instruments** | mix sample attack/tail with live oscillators/FM; layer multiple instrument sources | layers, velocity zones, blend envelope, phase/timing, allocation | M49,M51,M56,M20 | U | F/P · [Source group](05-evidence.md#dsp) |
| **M60 · Delay / echo / feedback and loop-history DSP** | sample delay and taps; feedback, wet/dry, shared ring history | time/rate, delay memory length, taps, feedback, interpolation, mix | M04,M20,M67 | U | P/F · [Source group](05-evidence.md#tdm) |
| **M61 · Reverb / room and return processor** | wet spatial effect with retained tail; standalone or shared Return | room/decay, damping, mix, channels, memory/algorithm | M04,M55,M60,M21 | U | P/F · [Source group](05-evidence.md#dsp) |
| **M62 · Chorus, flanger and modulated delay family** | time-varying taps; reusable delay/LFO building blocks; specific effects qualify separately | delay base/depth/rate, feedback, voices, mix | M24,M60,M65 | U | N/D · [Source group](05-evidence.md#dsp) |
| **M63 · Tremolo, vibrato, amplitude/ring and phase modulation** | apply shared or per-voice modulation to amp/pitch/phase, voice modulation/robot effect | source, depth, frequency, mix, target, saturation | M24,M25,M50,M67 | U | F/P · [Source group](05-evidence.md#dsp) |
| **M64 · Drive, distortion, waveshaping and optional dynamics** | nonlinear gain/drive; compressor/gate/limiter as separate optional algorithms | drive, curve, threshold, ratio/time constants where supported, mix | M04,M22,M26,M67 | U | F/N · [Source group](05-evidence.md#dsp) |
| **M65 · Sample rate / phase interpolation and conversion** | PCM format conversion, indexed interpolation, resample, channel select/fold; pitch-related cursor | source/output rate, step, interpolation/filter, format, loop state | M04,M67 | U | F · [Source group](05-evidence.md#storage) |
| **M66 · Audio analysis and test signals** | waveform/spectrum/envelope/peak, impulse/sweep/reference source, trace inputs | window/rate, spectral resolution, source/tap, capture duration, seed | M04,M23,M26 | U/T | F/P · [Source group](05-evidence.md#acoustic) |
| **M67 · Numerical primitives and shared native kernels** | fixed-point/float types, saturation, rounding, tables, gain, lookup and efficient math helpers | numeric profile, precision, ABI, table placement, compiler features | M04 | U | P/F · [Source group](05-evidence.md#native) |
| **M68 · Optional DSP-VM interpreter and existing assembler semantics** | execute retained bytecode for compatibility/reference or author-selected module; not mandatory for all DSP | program/format, buffer map, instruction features, configured state; native path independent | M04,M49,M67,M69,M70 | U | P/F · [Source group](05-evidence.md#dsp) |
| **M69 · Programmable MIDI Signal Processing (MSP)** | whole ordered event windows, inspect/emit short messages, autonomous output, shared registers | public MIDI ports, input grouping, program, output capacity, state | M14,M19,M27,M68 or native backend | U | F · [Source group](05-evidence.md#dsp) |
| **M70 · Mixed audio/MIDI/automation native programs** | one module with any combination of audio/MIDI/control ports, custom algorithms and service calls | manifest ports, state, imports, resource binding, schedule, target ABI | M02,M04,M14,M27,M67 | U | F/D · [Source group](05-evidence.md#native) |
| **M71 · Native program library and instrument selection** | select prepared module/program variant, shared code/table dependencies, activate/deactivate prepared slots | package/catalog identity, dependencies, activation, code/state limits, chosen binding model | M02,M49,M74 | U | P/F/D · [Source group](05-evidence.md#native) |
| **M72 · Lua runtime, bindings, temporary console and pack helpers** | setup/macro/script with explicit calls; private console workspaces, shared musical state; release runtime when no longer used | Lua version, enabled libraries/bindings, heap/state, script/job lifetime, console source; explicit native init/shutdown | M12,M27,M38,M73,M67 | U | P/F · [Source group](05-evidence.md#lua) |

### Media, recording, persistence and host tools

| ID and capability | Function / semantic interface | Configuration | Dependencies and related HAL | Target class | Evidence |
| --- | --- | --- | --- | --- | --- |
| **M73 · VFS / object-store portable service** | logical volume/handle, named records, read/write/replace/invalidate; byte range and lifecycle | mount table, object ID/version, range, mutability, cache/ownership, storage adapter | H28,H35–H39,M06 | U | P/F · [Source group](05-evidence.md#storage) |
| **M74 · Asset catalog and instrument library** | discover installed samples, presets, wavetable and module blobs; select via identity, name/bank/program | catalog generation, relative paths, asset formats, hashes, indices, missing-media status | M73,M71 | U | P/F · [Source group](05-evidence.md#storage) |
| **M75 · SoundFont / Decent Sampler metadata and preparation** | parse supported SF2/loose DS regions, layers, velocity/root/loop/release; browser index and prepared sample bank | supported subset/format, bank/preset, root/velocity, conversion, media refs, unsupported warnings | M73,M74,M76,M65 | U/T | P/F · [Source group](05-evidence.md#storage) |
| **M76 · WAV / PCM and MIDI file codecs, import/export** | read/write supported WAV PCM and MIDI file events; container alignment/format and channel metadata | PCM format/rate/channels, path, MIDI tempo/timebase, length/format constraints | M65,M73,M30 | U/T | P/F · [Source group](05-evidence.md#storage) |
| **M77 · Stream service, prefetch and sampler cache policy** | prepare/ready/arm/start, source cursor and FIFO/track mapping, seek/refill/drain | source range/rate, destination ring, usable depth, loop, conversion, watermark, starvation policy | M06,M04,H39,H40,M73 | U | P/F · [Source group](05-evidence.md#storage) |
| **M78 · Audio recorder and capture tap** | copy rendered/input audio to memory or async storage; timestamp, record/write/flush | tap/ports, format, duration, destination, buffering, start/stop, overflow outcome | M04,M20,M77,M73 | U | P/F · [Source group](05-evidence.md#storage) |
| **M79 · Tape looper, print, overdub, undo and replay** | record rendered sound, loop it, free original voices, play another instrument, mix feedback and retain previous take | length/free-loop pulse, channels, take IDs, feedback, wrap timing, storage quotas, undo | M78,M77,M28,M20 | U | F/P · [Source group](05-evidence.md#sequencer) |
| **M80 · Project serialization and exchange** | versioned project state incl routes/parts/score/assets/tape/settings, decode/encode across platforms | schema/version, references, generation, format, selected settings, size/compatibility | M13,M30,M38,M73,M74,M79 | U | F/P · [Source group](05-evidence.md#crossing) |
| **M81 · Patch/package reader and prepared plan loader service** | resolve installed content by identity, load prepared patch/plan, report missing/corrupt; no full planner | package/plan IDs, sections, target/catalog compatibility, source/destination, explicit activation | M02,M08,M73,M80 | U/K | D/F · [Source group](05-evidence.md#architecture) |
| **M82 · Save As, Use at boot, recall and recovery** | separate save/boot selection, restore stopped, committed state and previous take, recover missing media | boot preference, target store, generation, checkpoint policy, restore/migration | M73,M80,M81 | U | F/P · [Source group](05-evidence.md#storage) |
| **M83 · Library browser / mMedia and program selection UI** | browse folders/presets, audition, active vs candidate selection, cancellation, visible missing/unsupported | view/search/sort, source IDs, current candidate, program, UI feedback | M74,M75,M38,M46 | U/T | P/F · [Source group](05-evidence.md#storage) |
| **M84 · MIDI–CV/Gate and clock mapping** | convert notes/CC to pitch CV/gate/trigger and reverse; musical scaling, optional routing | 1 V/octave profile, reference note, range, CC/scale, gate length/clock policy; HAL calibration separate | H54,H55,M14,M16,M29 | U | D/N · [Source group](05-evidence.md#cv) |
| **M85 · Computer configuration compiler / parser / package authoring** | compile board/profile/performance descriptions; parser/grammar/regex and binary pack tools as useful | syntax/schema, target profile, symbols/references, errors, generated manifest | M13,M27,Shared Architecture | T | D/F · [Source group](05-evidence.md#legacy) |
| **M86 · Native compiler, packer and offline linker** | C/C++/Faust/ASM and optional other frontends; ELF sections, relocations/imports, package, final image | target ABI, compiler flags, section sizes, direct/context profile, providers, resource binding | M67,M70,Shared Architecture | T | F/D · [Source group](05-evidence.md#native) |
| **M87 · Global resource planner and deployment builder** | allocate board/node arenas, slots, HAL resources, dependency closure, schedule/lead; output explicit plans | topology, GPIO/PIO/DMA, memory profile, module+asset manifests, clock/transport, flash catalog | M85,M86,M09,M10 | T | D/F · [Source group](05-evidence.md#architecture) |
| **M88 · Computer workbench, editor, visualizers and simulator** | Studio/mMedia/virtual stack, APC/P85/HAT/HID emulation, debug/rehearsal, export and deployment | selected real/virtual adapters, target, fixtures, graph, editor/project config, device permissions | M85–M87,H51,H58 | T | F/P · [Source group](05-evidence.md#browser) |
| **M89 · Probe/diagnostic host tools and test fixtures** | flash/debug CLI, digital capture/replay, trace/logic analyzer, acoustic check, cross-build tests | board IDs, assigned transport, artifact/fixture hashes, capture setup, comparison/tolerance | H63–H65,M12 | T/S | P/F · [Source group](05-evidence.md#probe) |
| **M90 · Network session / MIDI Room coordinator** | order shared musical actions across clients, local audio, independent views and reconnect; native/host session peer | session/seat IDs, ordering window, permissions, server route, recovery/connection policy | H58,H59,M38,M80 | U/T | F/P · [Source group](05-evidence.md#network) |

## What an individual module package must declare

The catalogue is the input to, not a substitute for, the later contract work. For a selected package and target variant declare:

- Identity/version, target ABI, binding model, providers/imports/exports and explicit lifecycle.
- Named resource ports (PCM mono channels, MIDI events, parameter banks, commands), direction and format, arena region length/alignment/mutability, optional HAL capabilities.
- Code/constant/initialized/BSS sizes, per-instance/per-voice state, shared dependencies, stack, heap/scratch, and where each may be placed.
- Clock/processing cadence, per-entry execution mode, inclusive timing and workload bounds, required service interval, timing profile/qualification evidence, ordered jobs and any state that continues while a route is disabled; explicit semantics for changing parameters/presets, stopping, release, disconnect and activation.
- Configuration fields/units/defaults/allowed ranges; what is installation-time, performance-load-time or live.
- Native host/WASM conformance fixtures, target compile/link and (where relevant) actual hardware timing.

The [Crossing 1.5 size report](../architecture/evidence/crossing-1.5-footprint.md) is a useful prior: Lua ~56 KiB, sequencer ~26 KiB, APC ~21 KiB, P85 ~19 KiB, Patchbay ~7 KiB and most individual voice kernels under 1 KiB of linked flash attribution. These are not new package reservations, and the complete 339 KiB software/remaining-data subtotal does not include future SRAM state or all linking overheads. No fixed pool size follows from these numbers.

## Boundaries worth preserving

```mermaid
flowchart LR
  H[HAL MIDI / HID / GPIO / audio endpoints] --> E[Event and PCM buffers]
  E --> A[APC / P85 / HID mapper / MIDI processors]
  A --> P[Patchbay]
  S[Transport / sequencer / automation] --> P
  P --> V[Instrument rack and native instruments]
  V --> G[Audio graph / mixer / sends and returns]
  G --> O[HAL audio sink / TDM]
  G --> T[Tape / recorder]
  T --> G
  R[Asset / stream service] --> V
  G --> M[Meter / session projections]
  M --> D[LED / OLED / LCD / remote feedback]
```

A MIDI keyboard is a HAL device; P85 Wrap is a musical controller module. An LED strip is a HAL sink; Key Lights is portable projection. A mouse/keyboard/touchpad is an input endpoint; HID-to-modulation is a musical mapper. The SD block driver is HAL; stream, sampler and tape semantics are portable services. Board GPIO/ADC calibration is HAL; musical MIDI–CV mapping is portable. A shared buffer's contents are not necessarily MIDI messages: waveform data, control values and timed records have distinct formats and lifetimes.

The [existing product baseline](../../docs/one-minimidi.md) remains the source for specific user-facing behavior: 16 default slots, drums on 10, separate System cable, independent audio/MIDI routing and local view navigation, two APC banks, P85 command chart, recording and replay, project exchange and explicit Panic/recovery. The new architecture does not silently replace those musical requirements. Where a previous experiment loaded new code during live audio, the prepared-image architecture preserves equivalent musical control with preloaded alternatives rather than requiring arbitrary live relocation.
