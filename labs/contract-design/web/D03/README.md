# D03 · Play a chord with one voice kernel

Play C, E and G together. Release E and strike B on the same frame. The release tail gives up its slot first. In the solo case, steal a repeated C and check that the first key-up spares the replacement.

    D02 keys → LimitVelocity → Synth<3> ──┐
    D02 hits → Sampler<4> ────────────────┴→ Mixer → Gain → D01 PCM
    MIDI clock → ClockLamp PB → one pending indicator → RR → serial TX

[Header](contract.hpp) · [Executable](examples.cpp) · [Decisions](DECISIONS.md) · [Checks and playback build](CHECKS.md)

## Run

In this directory use GCC 12.2.0 and C++17. Keep these paths under the same contracts root. No SDK or linked library beyond the standard toolchain is required.

* [D02-final](../../D02/final/contract.hpp) at 29dfd601b3bfb0fe36403539b1da50f6165921b1 includes D01.
* [D01-final](../../D01/final/contract.hpp) at 1849d20afadfa6b5a44754b4488567036c44d024 supplies Block, Track and Pcm. No other design dependencies.

```sh
c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo
./demo
```

Observed on x86-64, exit zero

```text
solo 4096 stolen 2048 pedal 2048 tail 1024 end 0
trio 6144 velocity 63
matched 32 frames; mono 288 trio 312 table 320 bytes
Tracks retrigger 1100 flip 2100 CC 1100 missing 100 choke 2100 bus 3622
Rhythm retrigger 1100 flip 2100 CC 1100 missing 100 choke 2100 bus 3622
fault frame 30 3232 delayed 0 MIDI 0
lamp 1 fixed half 0 float half -1
```

## Wire one job

Use namespaces minimidi and minimidi::processing. This is the solo connection in main, with the prepared square-wave table and CHECK assertion supplied there.

```cpp
const Instrument patch{&table,1,0};
Job<Synth<1>> solo;
MidiWindow keys{};
Pcm mono{};
CHECK(solo.prepare(patch)==ok);
CHECK(keys.append(1,{0x90,c,127},2)==sent);
CHECK(solo.pb(0,{&keys,&mono})==ok);
```

* **Build.** Choose a processor and its fixed workload. Job<P>::work reports 32 frames, sample rate, voice or lane count, audio and MIDI window arities, maximum input events and hasRR. Bind the exact processor, arithmetic profile and rate offline. Reject a mismatch with the prepared tables. All examples and tuned use 48 kHz. A MIDI input is a whole D02 window, up to 51 ordered events, even when only one voice is available. The manager consumes events once. No per-voice message buffers.
* **Prepare while stopped.** Supply a live, exclusively owned Job per instance. prepare copies the small Setup and initializes private state. Pin pointed-to tables and clips through stop. ClockLamp holds a dedicated serialized TX stream. Check asset lengths, target ABI, actual placement, aliases, helper closure and budgets offline. Wrong port types and zero voice counts fail compilation. A null table, invalid channel or second live prepare returns invalid.
* **Per block.** Run each admitted job once in declared order on its assigned core. Resolve pointers from a coherent D01 binding snapshot once per port. Supply the absolute block and a fresh Ports view including current parameters. No retained port pointers. An empty MIDI window is valid. Finish downstream readers before recycling storage. Use synchronized handoffs and confirmed retirement for other cores or DMA. The caller owns monotonicity and any deliberate input/output lead.
* **Service.** When hasRR is true one RR call grants one bounded step. Otherwise a live job returns idle. The lamp toggles on F8 and offers only its latest indicator. Full TX leaves it pending. No background waiting. This coalescing applies only to the light, never to notes. PB and RR share one owner and cannot overlap.
* **Retire.** Quiesce before stop and before freeing pinned data. stop deactivates the job and forgets the setup. State storage remains until reset. Never access retired assets, even on assignment or destruction. A later successful prepare resets state. Disconnect or Panic requires the owner to silence affected outputs and retire queued events as well.

Results are ok (0), idle (1, no service progress), invalid (2, bad binding or arguments), stopped (3) and fault (4). Publish PB output only on ok. An empty successful block may contain silence or a continuing tail. An invalid call changes neither state nor storage, so old bytes can remain. Fault may leave partial output and disables PB and RR.

**Owner recovery.** On any unsuccessful PB call, before publication, transfer or clock advance, call discard on each exclusive destination using the owner's valid binding. This zeros PCM or resets MIDI count. Alternatively suppress every dependent use through retirement, including delayed reads. Admit in-place output only at the original's last use. Reserve a separate destination when the original must survive. Report faults, reconcile held notes and queued releases, quiesce, stop and prepare afresh. Never replay a partial block. No rollback of other jobs. A deadline miss is a separate scheduler decision.

## Worked paths

**Solo and chord.** The helper note<Pitch::C,4>() yields MIDI 60. frequency and tuned prepare an equal-tempered 48 kHz table at compile time in the example. Place the resulting const data in SRAM on MCU playback builds. The demonstrator uses a coarse 16-bit phase and a 32-sample square wave. Velocity sets integer level. Release reduces level by 32 per frame after rendering, ending in at most four frames. These are observable probe choices, not a prescribed synth sound.

One manager owns one prepared port and zero-based MIDI channel. Prefer free, then earliest release, then oldest held or sustained. Cut a stolen voice immediately. FIFO ordinals count even stolen attacks. The second C starts at frame 6, the stale off at 7 does not kill it, sustain holds through frame 15 and the tail ends by 18. The client also forces a 65536th unmatched strike on one key. This faults instead of wrapping. At frame 31 the test observes the partial future block, then calls discard before advancing. Every sample is zero both at current time and one block into history. A rejected velocity limit leaves 51 stale entries until discard. D02 release protection remains mandatory upstream. For direct voice control or different policies use another processor with the same job boundary.

The MIDI-only velocity limiter caps positive attacks, preserves offsets and passes all 51 entries including the last release. Separate output required. Three voices share the exact same table. A future D01 slot becomes current without a copy. Three separately dispatched solo jobs and two mixers match all 32 samples for this nonsaturating chord. The terminal E release, B attack and stale E release also test the batch in the next block. Only the comparison fixture pre-separates notes into three inputs.

**Samples and automation.** The two synthetic profiles use different local ports. A MIDI channel selects a lane, the key selects an immutable mono clip. A positive hit restarts the head, replaces the previous clip even when missing, and cuts matching nonzero choke groups. A null zero-length or out-of-bank clip means deliberate silence. A declared nonempty clip with no data fails preparation. One-shots ignore releases. CC7 sets lane gain from its frame onward, zero mutes and 127 is unity. The probe ignores strike strength beyond distinguishing a hit from release. The other lane contributes 100 throughout. At frame 12 a flip changes the clip, 13 is a stale off, 14 halves the sample, 16 cuts to silence and 24 closes the other hat. The independent synth remains polyphonic. Keep old sample generations live until every reader and transfer retires. Longer clips than 65535 frames require another implementation or staging.

**Audio only.** Mixer adds two planar PCM16 inputs with saturation. Gain processes one lane in place or into a distinct output. Both permit exact whole-window aliasing, no partial overlap. The first combined sample 7244 becomes 3622. The amplifier uses a per-block Q1.15 parameter. Sample-accurate changes use timed events as in the sampler. No master normalization is implied.

## Native boundary and costs

For a fixed provider use a concrete alias and emit MINIMIDI_JOB_V1(trio, Trio) once in a C++ translation unit. The loader or typed host supplies a constructed Job and live matching Setup and Ports objects. A C scheduler can pass these opaque pointers directly. Bind by version, target calling convention, processor type, profile and exact schema. The exported symbols for this example have the following C declarations after including stdint.h.

```c
uint32_t trio_prepare(void *, const void *);
uint32_t trio_pb(void *, uint64_t block, const void *);
uint32_t trio_rr(void *);
void trio_stop(void *);
```

No C++ objects passed by value, virtual dispatch, exception propagation, global registry or per-sample callbacks. The facade checks null pointers, not arbitrary memory or mismatched types. Use Job directly for static wiring. The example uses the C symbols for the group and direct typed calls elsewhere. A provider implements Setup, Ports, work, valid, process and optionally step. Value-initialize Setup and Processor. Setup must support copy assignment and Processor must accept assignment from a fresh value. Make calls nonthrowing and serialize lifecycle with PB and RR. Both entry paths follow the same rules. Providers return ok, invalid before mutation or fault. Only RR can also return idle. Job supplies stopped. Give each processor a bounded implementation and an audited profile. Variable frame counts, generated ELF bindings, loaders, schedulers and production DSP are excluded.

Measured Arm layouts here are 4 bytes per mono kernel state, 10 per managed slot including that state, 260 per ledger, 280 per solo Job, 300 per trio Job and 320 per shared table. A four-lane sample Job uses 44 bytes before its bank. The trio pays one PB dispatch and up to 96 slot visits for audio. Three solo jobs pay three dispatches, three ledgers and separate routing, plus two mixer calls in this comparison. Both still execute the actual voices. Individual mixing can clip earlier. See [decisions](DECISIONS.md) for admission bounds and [checks](CHECKS.md) for measured results.

## Hear voice stealing

Play the embedded bar at 125 BPM. Disable the melody and compare three voices with one. C, E and G overlap in the trio. In solo mode each attack takes the same slot. Each beat ends with all three releases. A minor, F and G follow C. The second port has its own solo job and reads the same D02 window. Both use a shared sine table. The separate [listening client](listen.cpp) uses the approved synth with longer notes than the console fixture.

The page renders 2880 blocks into two PCM16 planes at 48 kHz through C++ compiled to WASM. JavaScript combines the planes and Web Audio loops the buffer at 0.32 master gain. Changes rebuild the bar and crossfade for 8 ms at the same position. Highlights follow the audio clock. Mute keeps time and Stop resets the playhead. The HTML embeds the code and sound generation for offline listening. No production transport, external assets or hardware.
