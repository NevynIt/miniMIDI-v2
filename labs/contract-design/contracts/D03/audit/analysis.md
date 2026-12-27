# Processing coverage audit · D03 and its D04 boundary

**Finding.** Keep one typed job model for sources, sinks, mixed programs and synths. A provider with only background work needs a way to omit the block entry in the standard native export. Two units expose that same gap. The other immediate concern is a source dependency. Removing the sampler definitions from D03 would currently break even a D04 trim-only build.

This audit preserves all approvals. The findings below are evidence for separate revisions. [Executable checks](CHECKS.md) · [Diagnostic source](probe.cpp) · [Searchable crosswalk](coverage.csv)

## Scope and evidence

The primary baseline is 5b073889c71df9e470f48587f86c26f248c94918. [Inventory 07](../../../../../firmware/inventory/07-binary-module-plan.md) defines the groups, [catalogue 03](../../../../../firmware/inventory/03-module-catalogue.md) their capabilities. The CSV retains all labels and IDs. Each row gives the execution mode, ports, instance lifetime, block and background work, bound to establish, representative source, verdict and exactly what ran. The 24 P rows contain 46 capabilities. The remaining 33 rows contain 44. Each M identifier has one primary owner. Carry this CSV with the future explanation, retaining these baseline verdicts separately from any later retest.

* **Direct** means the current job interface exercised the representative shape. A tested filter does not establish every mapping or DSP algorithm in its unit.
* **Composition** uses typed views, other jobs, callable helpers, pinned external storage or separately prepared bounds. Some constituent shapes ran. Unlisted functionality remains inspection only.
* **Other** assigns the principal operation to a different contract or phase. Optional processing roles are recorded too.
* **Gap** marks a failed general operation. P23 and P24 count the same native export failure twice by affected unit. The RR step itself works. Total rows by verdict are 7 direct, 25 composition, 23 other and 2 gap.

Source names Rnnn/file refer to the numbered Firmware research packages at their REVISION files, also indexed by the [research catalogue](../../../../firmware-rounds/README.md). Historical results are inspection unless CHECKS.md identifies a rerun. The approved D01–D04 handoffs and their research chains supply earlier evidence. Checked architecture history 92437f71 through 3a51b721, the 81 R204–284 workload families and the current Labs index. Architecture [03](../../../../../firmware/architecture/03-native-modules-and-linking.md) and [08](../../../../../firmware/architecture/08-module-execution-and-timing.md) allow different entry sets and require inclusive time bounds. The single 32-frame timeline, five HAL families and direct local shared buffers stand. No new runtime or application type follows from this audit.

## Five acceptance tests against the approved baseline

### 1. Independent extension · demonstrated

Continuity is a portless block sequence monitor with occasional reporting. Setup borrows one caller-owned result cell through stop. One PB call compares the absolute block and advances private state. One RR call reports progress. It rejects a null binding, starts idle, reports 41, detects a missing block on 43, returns stopped on service, then recovers after stop and fresh prepare at 100. No scheduler, heap, table or extra header operation. The diagnostic deliberately treats a gap as fatal. That policy belongs to this provider.

Source, Sink, History, Mixed and Background exercise distinct public entry shapes. The independent source supplies a 12000 pulse. A native mixed entry halves it, preserves an event at 5 and emits CC74 at 31. The sink measures 6000. A full input leaves no space for the extra event. Rejection precedes mutation and the owner discards both destinations. This is a declared expansion constraint for that transformation, never a new D02 capacity. The history test recovers 12000 after 256 blocks.

### 2. Remove the examples · compilation passes, separation incomplete

Each pinned header compiled alone in a translation unit with only its transitive headers. None imports a demo. The approved D03 file nevertheless defines oscillator tuning, Voice, the allocation ledger, Synth, Clip, Kit, Sampler, limiter, mixer, arithmetic policies, gain and clock feedback alongside the generic API. A scratch isolation test kept the declarations through the native macro. The prefix compiled. The unchanged D04 header then failed on Clip and Kit even for Trim alone. This is a dependency diagnostic, not a failure of the original approved pair.

Preserve a reusable mono kernel, separate voice manager, tables, numeric utilities and the real polyphonic consumer in independently compiled support. Preserve the typed setup, bounds, lifecycle, result and recovery conventions. D04 Queue itself needs only value types and ticket discipline. Trim, fixed packing, plan selection and asset lookup are specific uses. Keep clip selection beside the chosen sample representation. Splitting by dependency lets a route caller and a storage queue compile without a synth or kit. A forward declaration cannot supply the member accesses and by-value descriptors used by lookup and atHit. Move those dependencies together when both revisions are ready. Keep the approved dependency chain available to existing users.

### 3. Coverage · processing crosswalk

The following index complements the CSV. It separates evidence about hosting a workload from evidence about the algorithm.

| Unit | Capabilities | Interpretation |
|---|---|---|
| P01 | M14 M15 M16 M17 M18 | D02 delivers ordered messages. D03 limiter exercises a transform. Transport framing remains HAL. Splits, harmony and release ownership need bounded mapping state. |
| P02 | M19 M35 M36 | A generator writes a MIDI window without an input. Admit arpeggio and repeat bursts including all pending offs. |
| P03 | M20 M22 M23 | Mixer and Gain replay. Matrix dimensions, monitor taps and mute policy stay in wiring and processors. |
| P04 | M24 M25 M26 | Portless modulation advances without cables. Slew and envelope-to-event need typed value views and an output bound. |
| P05 | M28 M29 | The transport owns tempo and external sync interpretation. D01 block identity alone cannot define a beat. |
| P06 | M30 M34 M37 | A pinned score page supplies due events, automation and metronome hits. Admission covers the densest block. |
| P07 | M33 | A capture sink can retain an external ring. Keep 8 extraction needs opening state and an independent snapshot. |
| P08 | M50 M53 M54 M55 | Voice and Synth ran. Tables, envelopes and filters can share code across private states. The square-wave trace does not test a biquad. |
| P09 | M51 | An FM graph needs operator and edge counts beyond voice count. |
| P10 | M52 | Charge every partial and table read. A formant preset adds no job kind. |
| P11 | M56 M58 | The ready sample path ran. Streaming and GM zones add page ownership, selection and rate work. |
| P12 | M57 | Both profiles verify retrigger, flip, stale release, CC and choke. No format switch in Job. |
| P13 | M49 M59 | The tested batch shares a table. A layered rack expands hits and has its own stealing and tail policy. |
| P14 | M60 M62 | External history wraps correctly. Delay tap count and modulated interpolation remain implementation costs. |
| P15 | M61 | R265's 15232-byte room illustrates why to pass an external arena. The probe tests lifetime and wrap, not reverb. |
| P16 | M63 M64 | Gain exercises in-place PCM. Modulation, distortion and detector memory need separate arithmetic bounds. |
| P17 | M65 | A converter can be called or scheduled. D04 pack runs once on the selected block. Ratio and interpolation bounds require additional proof. |
| P18 | M66 | Source and sink run independently. Freeze analysis inputs if later service outlives a block. |
| P19 | M68 M69 | VM and programmable MIDI fit typed window views. The archived backend rejects five events and cannot carry arbitrary D02 order plus offsets through its old record. |
| P20 | M70 | A native C-linkage entry consumes simultaneous PCM and MIDI. Bind configuration and exact port schemas offline. |
| P21 | M78 M79 | Capture and overdub reuse views and history. Undo generations and deferred saves have longer lifetimes. |
| P22 | M84 | Map MIDI and timed CV/gate edges inside the provider. Electrical calibration and output deadlines stay with HAL. |
| P23 | M90 | Room service needs no PB entry. Its peer epoch and finite action step are RR concerns. |
| P24 | M77 | Prefetch can run without a PB partner on the same instance. Separate the stream reader from refill and admit mandatory service cadence where needed. |

**Additional processing roles.** The other rows distinguish I01–I11 event production, feedback and console work, L01–L08 calls, E01–E09 infrastructure and T01–T05 host tools. [Labs](../../../../README.md#experiments) includes overlapping paths. APC Live and P85 feed P01/P02 and I01/I02. Android Crossing R176 under labs/android/r170 combines I06 with keyboard, split and kit paths. mMedia audition R272 selects P11. Patchbay live returns at 76d3d1df combine L01, P03 and P14–16. R282/slice.c combines prepared playback with the room coexistence case in R268. R283/lanes.c adds remote isolation. USB, stack, probes and E06 transport have mandatory service or maintenance responsibilities. They do not gain musical PB entries by sharing a processor. synth-engine and fixed-point briefs point back to P08–10 and E08. No additional device family or program-specific entry surfaced.

### 4. Planner uniformity · one demonstrated entry gap

One compile-time dimensional check accepts a zero-input source and a one-input sink, rejects the source with no output and rejects a mixed window with a 50-event inspection budget. Check 51 input events even when the transform can only accept 50 for one extra output. Validate event expansion separately before admission. Charge actual code, context, setup, scratch, state, external storage, bound calls, synchronization and arithmetic by exact provider and target. History and Gain declare identical Work. Only History here needs a 16384-byte ring. A schema and resource plan remain necessary. Adding a universal history field would not account for arbitrary state.

**G1 · RR-only native export.** R268/room.c and the independent refill side of R269/stream269.c need one step and no block operation. Background and Continuity have identical Work including zero signal arities and hasRR. Continuity must run per block. Background explicitly rejects a PB call. The typed RR-only path runs when process is omitted because unused template members are not instantiated. This lies outside the documented provider requirements. Exporting the same type via MINIMIDI_JOB_V1 then fails at Job::pb. The macro always emits both calls. See the controlled negative build in CHECKS.md.

The approved workaround is a rejecting PB stub plus correct external entry selection, or a separately maintained native wrapper. Neither makes PB presence discoverable from Work and the standard export alone. Inferring absence from port counts breaks portless state, as [DSP ADR 0025](../../../../dsp-vm/docs/adr/0025-run-active-programs-independently-of-port-wiring.md) explains. For D03R consider selecting PB and RR independently at build time, with the same selection driving emitted entries and the offline plan. A presence bit in existing offline metadata or derivation from available entry symbols suffices. No new runtime flag, scheduler branch or service-only superclass. D06 still owns mandatory versus best-effort grants. This finding concerns standard export and selection, not the feasibility of the underlying computation.

### 5. Unused cost · measured, with qualification limits

On x86-64 Source costs 4 bytes, History 16 plus its external ring, Background 24, Synth jobs 288 for one voice and 312 for three. WASM measured 4, 8, 12, 280 and 300 respectively. A shared table costs 320 bytes once. The D03 trio writes 64 bytes through one entry versus 320 bytes for three stems and two sums in the separate nonsaturating example. All voices still execute. For N slots and E events the approved manager's bound is (2E+32+2N)N visits, 420 at N=3 and E=51. Do not prescribe that allocator for all synths.

The native diagnostic object contains no named Synth, Sampler or ClockLamp body when only measuring their types. Header separation therefore primarily improves source independence. Enabling all four service export symbols increased the host object text accounting by 188 bytes, with unchanged BSS. The unnecessary service PB body alone measured 22/18 bytes on M0+/M33. A PB-only extension also exported an RR body of 20/18 bytes. Linker garbage collection may remove unreferenced code. Correctly omitting a grant already avoids dispatch. These counts establish neither cycle savings nor a deadline.

## Native, VM and Lua boundaries

* Native symbols carry fixed-width status and block identity, with trusted opaque addresses. The probe called the mixed entry via Process*. There is no general validation of a non-null pointer. Preserve ABI, schema and provider lifetime checks outside PB. R213 and R234 show target-specific linking. R252 rejected recursion, unknown calls, unbounded cycles and flash outside declared SRAM. R267/mixed.c admits one input event in its fixture. None of those prototype limits is a D03 rule.
* Original [miniMIDI v1 assembler](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp#L103-L177) accesses wave and global state. labs/dsp-vm/src/vm.cpp at 83099f30 checks execution budgets and buffer access. ADRs 0022, 0024 and 0026–28 preserve ordered mixed windows. R266 at 25a05e05 checks bounded bytecode before execution. The optional probe exercises its actual C entry independently. Reject incompatible programs offline or supply a bounded compatible backend. Splitting a window into multiple whole-block runs advances audio repeatedly. No general VM adapter was tested.
* R261/console261.c at 22f87315 uses a 128-instruction hook, up to eight resumes and one outstanding request. Its evidence records runaway recovery, syntax failure and session invalidation. The mailbox probe tests only one bounded byte read per RR grant. No Lua execution claimed. Keep optional state and teardown in I11/D09, copied actions in D04/D08, deadlines in D06. No retained PB view, general coroutine ABI or implied GC/native call bound.

## External and replay limits

Primary comparisons accessed 2026-12-27. [CLAP 1.2.2 plugin.h](https://github.com/free-audio/clap/blob/1.2.2/include/clap/plugin.h) distinguishes processing and main-thread notification. [LV2 Worker 1.2](https://lv2plug.in/ns/ext/worker) separates non-real-time work and response. Neither provides miniMIDI admission or an RR cadence. [Lua 5.4.8 debug implementation](https://github.com/lua/lua/blob/v5.4.8/ldebug.c) counts VM instructions. A count hook does not prove a wall-time bound. Comparison only, no external code or assets copied. CLAP and Lua are MIT licensed and the LV2 specification is CC BY-SA. miniMIDI decisions take precedence.

D01–D04 executed both Circuit profiles. See CHECKS.md for coverage. The historical R200 retrigger trace at 548fea90 reports 24000 exact frames per profile with five cuts and four for missing flips. V08 must independently repeat frames 0, 3000, 7000 and +12000 with sustained B, independent Tracks polyphony, choke, automation, seeded transitions and compensated remote lead. Preserve original bytes and demand an explicit loss decision for restricted export outside playback. V02 must retest the revised service boundary and unused cost. V03 owns event pressure, V04 transfer cadence, V06 optional interpreter feasibility and V07 physical qualification. Replay across native desktop, browser WASM, Pi Zero, mobile, M0+ and M33 under separate profiles. No hardware, production changes, consumer publication or new API in this audit.
