# D03 research and decisions · 27 December 2026

## Agreed baseline

Primary checkout cce2c1df5b1e2eeb21c3ce7b22838b8a0b9d0cb6. Architecture at 3a51b7210ce367162545fa09c0f0e715133535c8, especially firmware/architecture chapters 02, 03, 06 and 08, firmware/inventory 06 and 07. The 57 rows of units and 90 capability mappings in 07 are grouped below. One scheduled PB invocation covers 32 frames. RR gets a bounded step, not an unrestricted thread. Preserve prepared core order, independent contexts, transitive call accounting and SRAM-only MCU playback. The application owns voice policy. Keep PB, RR, callable, startup and hardware service responsibilities distinct.

D01-final 1849d20afadfa6b5a44754b4488567036c44d024 and D02-final 29dfd601b3bfb0fe36403539b1da50f6165921b1 are the only code dependencies. Checked both headers against git show and followed both handoff graphs through every earlier proposal and review, including D01-listen. The shared memory and event evidence in D01/v1 at c742d545 and D02/v1 at 6ed657ea carries forward. A D01 view expires at the job boundary. A D02 list preserves raw note identity, ties, routing and timing. Neither can define a universal instrument.

## Use cases and observations

R204–284 refer to the numbered Firmware exports at their REVISION files, or the matching primary history. Source, results and negative cases below constrain the proposal. Prototype counts apply to their own builds. No earlier experimental contract is imported as the native ABI.

| Units and capabilities | Evidence and limits | Draft consequence or alternative |
|---|---|---|
| P01 M14–18, P02 M19/35/36 | R225 aaf3b6d7 transform.c retains split and pitch across a rule change. R242 timed.c reserves repeats with releases. Full output can strand keys | Process the whole ordered window once. Preserve original off bytes. LimitVelocity is one-to-one. Expanding programs preflight all consequences before publication |
| P03 M20/22/23, P04 M24–26 | R226 34973b21 mix.c tests 16×4 matrix, signed cancellation and clipping. R227 26dfbc30 shares one sine table | Two-input probe widens then saturates. Multi-input implementations can accumulate wider before one clip. Use timed events or PCM modulation rather than a last scalar for a varying signal |
| P05 M28/29, P06 M30/34/37, P07 M33 | R228 golden.csv stop at 8 and restart at 12, R243 mixed cue overflow, R244 history with pedals and FIFO | Keep audio block identity stable through musical seeks. Process all offset-zero and tied events before the corresponding sample. Score, history and seed decisions stay with owners |
| P08 M50/53–55 | R229 e871644d synth.h, synth.c and test.c use six voices, four boundary events and 128 pending counters. Tests cover steals, pedal, filter rails, Panic and quiet tails | Reuse FIFO principle and shared tables, allow D02 offsets and all 51 actions, independent of voice count. Separate allocation from the mono kernel |
| P09 M51, P10 M52 | R245 107f1eb6 fm.c compares four voices with six-operator graphs. R246 3854e9aa additive.c varies 1–8 partials. Reference PCM and spectrum checks pass | A voice count alone cannot price work. Declare the chosen graph, partial limit and lookup costs per provider. Keep immutable pitch data shared |
| P11 M56/58 | R247 5fd7de27 bank.c and test.c exercise layers, CC0/32, pedal, 32 allocations with 26 steals and missing data | Separate kits and pitched voices. Pin zones through last use. Layered or streaming banks need their own bounded expansion and readiness proof |
| P12 M57 | R248 c112ad74 kit.c cuts the lane then the opposite hat. Replays cover missing snare, trim, rejected fifth event and same-lane retrigger | Dedicated one-shot heads and explicit groups. Do not mix the four-hit fixture limit into a common ABI |
| P13 M49/59 | R249 87193225 rack.c, keys.c and take.c bind two layer contexts sharing six slots. At block 820 the default trace reports three warm voices, three bright tails and four steals. Moving join changes allocation | One manager per owner or explicit jobs. Keep FIFO obligations even for stolen attacks. No patch-global allocator. A layered rack must also budget multiple allocations per hit |
| P14 M60/62, P15 M61 | R250 18f14779 delay.c switches delay with a block fade. R265 08065a10 room.c uses 238 cleared cells (15232 bytes), rejecting short storage | Private persistent memories plus short-lived D01 ports. Never duplicate a room per voice implicitly. Explicitly charge transitions and history |
| P16 M63/64, P17 M65, P18 M66 | R251 level.c consumes a carrier and tracks gain. R230 pcm.c at 4× needs up to 128 source frames of advance. R231 meter.c and golden.csv separate observation and analysis | Per-call parameters, typed views and bounded RR. Simple Gain does not promise interpolation or discontinuity smoothing. Frozen analysis outlives a PB pointer only with explicit storage |
| P19 M68/69, P20 M70 | R266 25a05e05 check266 bounds its legacy subset, reporting three rejection codes. R267 7f0dee29 mixed.c interleaves two 136-byte states and checks 192000 samples plus 6000 block traces | Same call shape with processor-specific port schemas. Interpretation needs validated paths and finite iterations. No fixed four-message ceiling for native consumers |
| P21 M78/79, P24 M77 | R232 tape.c uses distinct stereo lanes and quiescent undo. R269 holds a cursor over four empty blocks. R279 holds simultaneous physical read/write | Pre-stage complete PCM and define late/fault policy. Do not wait for storage or assume the 19-turn prototype is a budget |
| P22 M84, P23 M90 | R233 cv.c ordered gate and clock including pulse wrap. R268 separates duplicate/lost packets and pending turns | Non-audio PB may have no audio ports. ClockLamp coalesces display state only. CV, network and guaranteed service have separate deadlines |
| I01–I05 M39–43/47, I07–I09 M45/46/48 | R210/211/220–222/235/239/256/257/259/260 panel, lights, display and controller cases. R257 detach leaves independent cable active | Use PB only when musically required. RR handles bounded feedback and pickup. Keep release obligations and protocol state per binding. No frame-buffer dependencies in every job |
| I06 M44, I10 M83, I11 M72 | R258 session views, R261 Lua, R272 library auditions | Snapshot changes at safe boundaries. UI/console progress never blocks PB. Script suspension belongs to D09 |
| L01 M13/21, L02 M27, L03 M38 | R223 two coherent route edits, R224 last touch, R240 applied actions. Pulling a cable may strand releases | Resolve one binding revision per call. Keep explicit instrument cleanup separate from Patchbay edits. Share code, not writable state |
| L04 M31/32, L05 M71/74, L06 M73, L07 M75/76, L08 M80/82 | R215/238/241/262–264/273 prepared scores, zones, pinned revisions and takes | Prepare while stopped or publish a complete immutable generation. Calls are charged to the caller. Keep parser, storage and packaging outside D03 |
| E01 M01, E03 M07, E04 M09, E05 M10, E09 M08/81 | R205/216/217/236/254/255/281 bootstrap, stale registration and replacement | Construct compatible objects before activation, retire before reusing addresses. Engine owns image lifetime, initialization dependencies and target matching |
| E02 M02–06, E07 M12 | R204 1ce55d19 fw.h uses a test observation word. R206/207 introduce clock and leases. R214 scheduler.c distinguishes returning overrun and RR deferral. R218 diagnostics bounded | Typed success results, no per-sample lease, one state owner. Retain every admitted PB turn, account for RR, IRQ and service separately |
| E06 M11 | R237/278/280 receiver-local windows and reduced digital lanes | Bind local views only. Schedule compensated target blocks. Remote pointer transport and universality of lead are excluded |
| E08 M67 | R208 e559e604 numeric208.h, golden.txt and evidence.txt agree across native/WASM for 2377 vectors and 65536 Q15 round trips, including a deliberate half-step distinction | Specify rounding per kernel. Keep setup math out of the oscillator. Reuse shared tables and test conversions at the boundary |
| T01–T03 M85–87 | R212/213/234/252/253/270 show package variants, link checks, branch analysis and stale profile rejection | Static Work dimensions plus selected image, compiler, placements, complete provider closure, stack and inclusive bounds. Formats cannot guarantee execution time |
| T04–T05 M88/89 | R204/274/282/283 host playback and worker recovery. R271/275–277/284 finite physical fixtures | Compare state and PCM, reproduce failures. Separate evidence for each target, binding and concurrent workload |

## Earlier evidence and contradictions

The v1 [envelope](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/envelope.h) and [assembler targets](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp) distinguish attack and release. [Original DSP](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.h) indexes shared slots using a time reference. Preserve separate event effects and shared buffers, taking absolute block time from D01.

At the primary pin see labs/dsp-vm/docs/adr 0010, 0015, 0022, 0026–0028 and src/rack.cpp (history 83099f30, d90c98c5, 584c62cb). A whole patch runs in declared order. Different instruments may consume the same chord differently. Release and attack at one offset must both execute. Silence cannot imply retirement. Use explicit tail state. The reference rack supports custom and directed allocation, pedal state, source identity and a held list. The simpler draft manager specializes one port/channel and compresses the held history to counters. Use separate jobs or another processor for other policies. It does not impose FIFO on one-shots. R249 prefers the oldest attack among tails. ADR 0015 and R229 favor earliest release, which this proposal follows. Simultaneous pedal lifts use slot order.

R16's SRAM VM/native FM pair peaked at 614 µs for eight voices on its fixture. Another direct path computed correct samples but missed 396 deliveries at 40 voices. R17's readiness replay still missed 14 reads with two blocks of warning. R35/36 explicitly bind dependencies and move code. R213 5da3a0b6 supplies separate soft-ABI objects and an envelope dependency. R234 0f82d7eb changes a context destination at frame 64 where direct placement requires a different binding. The proposed job keeps the target code resident and resolves ports per block. No ABI compatibility with those experimental objects is asserted.

R252 6dde7bde measured 1818/1308 instructions versus caps 5280/4236 in two Pulse models with four events. R271 257039c4 profile.json pins the workload. R275 excludes failed IRQ stack pilots. R276 passed 30000 digital blocks for a non-audio USB profile yet records a separate reset failure. R277 holds host admission. R284 35452106 evidence.txt reports PB maxima 2363, 2542 and 2945 cycles for idle, peer and mixed runs, with mixed normal span 10250 and forced end 60099. Strict timing remains open. None of those bounds prices this code or permits skipping admitted jobs.

## Numerical profiles

Previous labs/dsp-vm/docs/voice-bench.md compares Fixed16, Fixed32, Float32 and Float64 on PC and Chromium, including scripted and native passes. fm-pico.md's six-voice RP2040 experiment uses 64 frames and a special prebound patch. Do not halve its maxima. lookup-precision.md separates phase resolution from lookup accuracy. The 16-bit phase here is a compact audibility probe, not a pitch-accuracy requirement.

R208 Arm wrapper objects reported 208 bytes fixed versus 224 float with nine unresolved float helpers on M0+, and 132 fixed versus 216 float with no unresolved symbols on hard-ABI M33. These objects differ in work and exclude tables and linked helpers. This project is MIT, copyright 2026 NevynIt. Fixed16::scale adapts R208 numeric208.h's Q1.15 product convention including wide signed multiplication, nearest ties toward positive infinity and saturation. Floating uses nearest with halves away from zero at the PCM boundary. A negative half is 0 versus −1. The illustrative velocity and lane scales use integer division toward zero instead. Never infer one universal rounding rule.

Target and arithmetic are separate choices. The demo selects Gain<> by default or Gain<Floating<Real>> via -DD03_REAL=float or -DD03_REAL=double. M0+ uses fixed first. M33 may use hardware float32 with a compatible full-image ABI. Pi Zero, desktop x86 and WASM can compare fixed, float32 and float64 where toolchain and measured budget permit. No SIMD requirement. No claim about Pi performance. The same D01 PCM16 and D02 bytes cross every boundary. These choices do not convert the entire synth to floating point. Wider integer or vector kernels can supply another scale policy. No runtime numeric tag or conversion loop between compatible providers.

Use 16-bit phase, indices, positions, ranks and sample storage. Widen only for products, saturation, accumulation and native addressing. C++ promotes small operands and the compiler may use register-width arithmetic. The only required 64-bit time argument crosses the entry once per block. The frequency helper uses double only in the example's constant evaluation. Never call it per sample.

## Allocation, cost and native checks

One code body with independent slots removes duplicated setup, not the work of playing each voice. A template-only prototype emitted separate allocation implementations for N=1 and N=3. Moving iteration to one non-template manager with an ephemeral pool view reduced the same client object's text from 6625 to 6173 bytes on M0+ and 5807 to 5341 on M33 before later ledger and test changes. Those are intermediate object comparisons, not linked savings. The current source keeps static storage sized by N. It shares a single non-template mono method and manager. Check compiler specialization and inlining at link time.

For N voices, process E ≤ 51 ordered events and exactly 32 output samples. Each attack scans at most N candidates plus N rank updates. An off visits at most N slots and releases at most one matching key with up to N rank updates. Pedal-up can release N voices and cost N² rank visits. A frame visits N slots and each finishing tail may cost another N updates. A loose per-block ceiling for slot visits is (E+32) × (N+N²), plus constant work per event and sample. For N=3 this is 996 visits, not 996 cycles. The 128-entry ledger occupies 260 bytes including count and pedal. Stealing cuts without a fade and can click. Admission must account for ledger exhaustion and every provider call. A larger instrument might justify explicit queues instead of scans.

Sampler visits at most 32L heads and E×L choke candidates, L ≤ 16 for this channel mapping. It reads at most 32L source samples. Mixer and Gain each write 32 values. Velocity limiting reads and appends at most 51 records. Lamp inspects at most 51 and offers one byte per service opportunity. Setup initializes state proportional to its fixed size and checks at most 128 clips. Budget initialization temporaries outside playback. Keep context, stack, bindings, helper code, active tables, samples and scratch in internal SRAM for baseline MCU PB. Clock, compiler, binding mode, linked hash, memory traffic, stack, IRQ, bus margin, cadence and inclusive bounds are separate profile evidence for D06/D10/D11. No allocation, wait, image loader, general plugin runtime or full DSP engine is supplied.

A separate C11 translation unit declared the four functions in README.md. It called preparation, block 17, RR and stop on a C++-owned trio and then observed stopped at block 18. The linked C++ host checked PCM 1234 from its supplied table. This verifies C linkage for opaque live objects. It does not establish a portable binary layout for persisted C++ state. The M0+ and M33 PB wrappers in the client object were 26 and 24 bytes before callees. Never add those sizes as time estimates.

## Circuit and platform replay

R187–203 are format and behavior evidence. R190 and R194 patch decoding and approximate synthesis, R192 scene chains, R193 slices, R195 controls, R196 rack and R197–203 exchange and audition stay upstream. Preserve original assets and unknown fields and require explicit loss decisions for restricted copies. No extra Circuit ABI. R200 548fea90 labs/usb-descriptors/r198/render.js and Circuit R200 retrigger.log report 24000 exact frames per profile with five cuts, four when missing, and a preserved Tracks chord. Finish the previous hit on the same lane even when the new sample is missing. R248 hat choke is a separate group policy. The client compresses these cases into 32 frames and uses CC7 for an observable lane change. This does not claim recovered native automation mapping. The independent synth is not subject to sample choke.

V02 should repeat with a larger admitted N and audit linked counts, code identity, indirect dispatch and actual PCM including release and steals. V03 should stress MIDI order and full fanout. V07 must qualify concurrency and DMA independently. V08 must repeat the real R200 positions 0/3000/7000 and +12000 with B sustained through 24000, absent flip, stale releases, independent Tracks polyphony and compensated remote timing. Repeat on PC/WASM, Pi, mobile, RP2040 and RP2350 as applicable. Physical timing, browser playback and production integration remain unqualified.

## External primary comparisons

Consulted 2026-12-27. No third-party code incorporated. miniMIDI decisions take precedence.

* [CLAP 1.2.2 plugin lifecycle](https://github.com/free-audio/clap/blob/1.2.2/include/clap/plugin.h) and [events](https://github.com/free-audio/clap/blob/1.2.2/include/clap/events.h), MIT. Separate activation from processing and preserve note identity. CLAP has a host negotiation model, variable frame ranges and explicit note IDs. D03 uses fixed blocks and local ownership over D02 raw bytes.
* [Faust architecture manual](https://faustdoc.grame.fr/manual/architectures/), living documentation. Separate generated DSP from its host adapter. A prospective backend must still validate initialization, memory closure and numerical semantics. No runtime or generated library linked.
* [Arm CMSIS-DSP v1.16.2 Q15 multiply](https://github.com/ARM-software/CMSIS-DSP/blob/v1.16.2/Source/BasicMathFunctions/arm_mult_q15.c), Apache-2.0. Its scalar saturating shift illustrates widened arithmetic but lacks the R208 positive half-step bias. Substitution would change negative half behavior.

## Reproduce additional checks

Run the README command first. From v1 with Emscripten 3.1.64 active, GCC 12.2.0, Node 22.24.0 and Arm GCC 12.2.1 the following compile and link the selected clients or compile target objects only.

```sh
for profile in fixed float double; do
  option=""
  if [ "$profile" != fixed ]; then option="-DD03_REAL=$profile"; fi
  c++ -std=c++17 -Wall -Wextra -Werror -O2 -fsanitize=undefined -fno-sanitize-recover=all $option examples.cpp -o probe
  ./probe
done
em++ -std=c++17 -Wall -Wextra -Werror -O2 examples.cpp -sENVIRONMENT=node -o demo.js
node demo.js
for cpu in cortex-m0plus cortex-m33; do
  arm-none-eabi-g++ -mcpu=$cpu -mthumb -Os -std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -c examples.cpp -o "$cpu.o"
  arm-none-eabi-nm -SC "$cpu.o"
done
arm-none-eabi-g++ -mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -DD03_REAL=float -mthumb -Os -std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -c examples.cpp -o hard.o
```

All native builds had the README output. WASM matched all musical values, with 280/300-byte solo/trio instances instead of 288/312 on x86-64. All three Arm objects referenced memcpy, memset and printf. No execution on either MCU. The test deliberately attempts invalid bindings, in-place MIDI mutation, ledger overflow, post-stop use and RR backpressure. No benchmark or release qualification.
