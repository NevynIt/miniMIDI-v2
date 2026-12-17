# Studio · play, stop, follow the write

[Play Harmony, inspect an emitted note or sing a bass line](midi.md). The MIDI chapter covers named program ports, optional voice allocation, local batches, live stepping, replay and USB. The original audio rack below remains available.

[Run the lab](../README.md#run) · [Open Studio](http://localhost:8101/studio.html) · [Play the guided examples](http://localhost:8101/guide.html#studio) · [Read the decisions](trace-scope.md)

```text
Keyboard or Web MIDI
         │ input port + channel
         ▼
   Keys · 6 voices ──→ B3[3v + 0, 1, 2] · note, velocity, gate
                            │
   Pulse ──→ B2[0] ──→ Glass × 6 ──→ mix ──→ speakers
                            ↑
               pause any part, inspect them all
```

**Hear two instruments.** In [Glass & Wire](http://localhost:8101/studio.html?patch=duet), press Listen for a 9.2-second [performance](../web/duet.js). Channel 1 plays chords on six Glass voices via B3. Channel 2 plays a four-voice Pluck via B4. Pulse writes the shared tremolo to B2. The browser test reopens this trace at Pulse’s STORE and checks that the exported WAV matches byte for byte.

**Start with [Glass ensemble](../examples/ensemble.rack).** Play chord or Connect MIDI. Select Debug, click PC 2 on Glass voice 1 and play a note on a free first voice. B3 contains the note before LKP_ARR reads it. Select B3[0] and press Last writer to find the original MIDI event. Select R7 and add a lane to see ADSR stages. Set a breakpoint on the ADSR instruction, then follow the level in R6.

| Goal | Action |
|---|---|
| Play a device | Use a browser with Web MIDI on localhost or HTTPS. Allow access, then filter by port and channel. Voices configures each instrument separately. Browser port numbers are assigned in connection order for this page. |
| Play without hardware | Click an on-screen key, use A S D F G H J K or Play chord. A short on-screen or computer-key tap gets a minimum 30 ms gate, even if audio is still starting. External MIDI keeps its own timing. Use All notes off to silence the instruments. The initial trace is a generated performance. |
| Inspect without silence | Arm, then Capture. Playback continues. Work in the recorded copy with Back, Step, Cycle, Block, Run N or Run to stop. |
| Change live state | Pause switches to Debug. The machine goes silent, drops arriving audio and defers note releases. Choose a register or writable cell, edit in normal units and fork. Resume from that point. A partial block can leave a short gap. |
| Follow modulation | In Orbit × Beacon, choose B2[0], Break on write and Run to stop. Last writer returns to Orbit PC 6. Remove the watchpoint and step. Add a lane, Zoom block and click the trace to inspect a frame. |
| Compare takes | Select Beacon R12, enter 660, Edit & fork, then Compare A/B. Replays use identical inputs and events. Save a stereo WAV or a JSON session before capturing again. |

## From a manifest to a running rack

```text
@instrument Keys 6 b3 0 oldest 0 0
@part Glass Keys mix
.shared controls b3 48
```

The [manifest loader](../src/package.cpp) reads the instrument name, voice count, shared bus, first cell, allocation policy, channel and input port. Zero accepts any channel or port. Append `always` for continuous processing. Each subsequent part specifies a name, instrument (or `-` for a free part) and `mix` or `mute`, followed by its assembly. Multiple parts may use one instrument. `mute` leaves shared writes audible through downstream readers.

- **Routing** · Each matching instrument allocates independently. Free voices come first, then the earliest release. With no spare voice, `oldest` steals the oldest held note and `drop` declines the new one. Key identities distinguish ports, channels and repeated notes. Note On with zero velocity releases. CC64 sustains. CC123 releases and CC120 stops. Disconnect clears that port.
- **Voice cells** · SLOT gives the first cell for this voice. Read the normalized key and velocity, then gate. NOTE converts key to phase increment. ADSR takes level, stage, elapsed samples and starting level in four consecutive registers. DONE lets the scheduler stop the part at frame end. An always-on part keeps running. The [voice contract](../../../docs/firmware-research/10-voice-events.md) describes the future Patchbay integration.
- **Execution** · One core, author order, ascending voice index within each part. Setup once. Apply events in frame order with their hooks. A newly active instance runs block once, then sample per frame, then postblock. A DSP cycle means one frame across the rack. A whole-buffer instruction remains atomic. Work units and CPU clock cycles differ.
- **Storage** · Voices share immutable program data. Registers and private buffers belong to each VM. Equal `.shared` numbers address the same persistent cells across packages. `.stream` windows start afresh each block. Bind inputs and outputs with `@track b0 in0` or `@track b1 out0`, as in [Streaming filter](../examples/track.rack). Mixing sums enabled parts and the output track. Mono parts feed both speakers.
- **Failures** · Live disables a faulting VM and preserves shared writes. A voice can reset on a new assignment. A free part needs reloading. Debug freezes the whole rack at the fault. The Fault isolation example pairs an infinite loop with an independent oscillator.
- **Limits** · Up to 16 instruments, 1–16 voices per instrument, 64 expanded instances, eight global bus numbers, 128 ordered events per block and a 1 MiB package. Each instrument reserves space for 128 key identities and 32 pedal routes. Available memory and render budgets can impose lower limits.

Use Library to activate checked packages in list order. Open accepts several files. `@package` separates local instrument names inside one composition. Shared bus numbers stay global. Overlapping writers are allowed. The host warns about likely collisions. A failed parse leaves the current selection intact. Activation replaces the running selection at a block boundary and may be audible.

| File | Contents |
|---|---|
| .dsp / .rack | Selected part as canonical assembly / current composition draft |
| .dvm / .dvr | Compiled single program / compiled selection. DVR1 includes a length-prefixed manifest, length-prefixed DVM1 programs in declaration order and an FNV-1a checksum. Match numeric profile and phase width. |
| .json | Same-build session with active source, draft, initial controls, watches, stops, recording, cursor and edits. It can contain microphone audio. It excludes device permissions, unselected library entries and external WAV files. |
| .wav | Selected history rendered as stereo PCM16 |

The package holds authored defaults. Use a session for a performance with changed controls. Use the same build and rate for checkpoints. The library lasts for the page session. Persistent boot selection, SD storage, physical routing and TDM transport remain separate experiments.

## Control path

The same C++ code maps a slider or CC position. Linear is the default. Append `log` for positive ranges or a table ID for a custom curve. Fine sends one engineering value to the selected part definition. A raw hex view exposes register bits. Keep index declarations for integer state.

[Polyphonic Twin pluck](../examples/keys.rack) maps CC71 to `0.05 × 200^(v/127)` seconds. At position 119 the decay takes about 7.16 seconds to lose 60 dB unless the gate releases earlier. DECAY uses a prepared multiplier in floating builds. Fixed builds store the small loss and carry the fractional remainder in a register. The control path computes the coefficient when the value changes. The spectrum uses a Hann window of up to 8,192 samples, dBFS vertically and equal width per octave from 20 Hz. DC stays outside the log axis.

## Native integration

```sh
build-FLOAT32/cli pack examples/ensemble.rack build-FLOAT32/ensemble.dvr
build-FLOAT32/cli disasm build-FLOAT32/ensemble.dvr
build-FLOAT32/cli trace build-FLOAT32/ensemble.dvr 1 77
```

The trace command plays C4 and prints every instance at zero-based block 1, instruction count 77. For a host debugger use [Debugger](../include/dsp/debug.hpp) and [Recording](../include/dsp/recording.hpp). For playback, prepare a [Rack](../include/dsp/rack.hpp) outside the render loop, add or load each package, then call `begin`, `run` and `output`. Supply null for silence or an array of eight float channel pointers with nulls for unused inputs. Callers provide frame-sorted events. [Examples and checks](../tests/rack.cpp) exercise both paths.

## Recording experiment

**Use one checkpoint every 16 blocks in Studio.** In this test, moving to 64 saved about 45 kB per second while increasing median seek time by a factor of five. Every-block checkpoints used almost three times as much memory as the chosen interval. The native offline recorder keeps a checkpoint per block for simplicity.

| Checkpoint spacing | Render ms per second | Seek ms | Estimated bytes retained |
|---|---:|---:|---:|
| Off | 31.731 [31.621–33.267] | — | 0 |
| 1 block | 32.310 [32.012–48.375] | 0.089 [0.088–0.957] | 1,346,164 |
| **16 blocks** | **31.796 [31.742–33.292]** | **0.694 [0.088–1.231]** | **462,832** |
| 64 blocks | 31.784 [31.730–31.886] | 3.466 [0.093–5.753] | 417,688 |

The original plus three modulation-speed edits used an estimated 1,526,956 bytes after replay. Switching among cached histories took 0.781 ms [0.758–1.045] across 32 switches. Re-rendering a pair and calculating peak stereo difference took 70.219 ms [64.635–81.725] over seven trials. Comparisons run on demand.

- Reproduce with `taskset -c 9 node tests/studio.mjs --measure` after the [web build](../README.md#run). Linux, Ryzen AI MAX+ 395, Node 22, Emscripten 3.1.64, Float32 WASM, 32-bit phase. One warm-up, then seven trials in rotating order. Entries show median [min–max]. Ten seeks per trial used exact block output checks. Render ranges overlap.
- Each run produced 375 blocks of 128 frames at 48 kHz. Six staggered attacks every 128 blocks, release at block 90 of each group, CC74 every 23 blocks, two watched values, no audio input. Render timing includes event handling, DSP, copying the left channel and the chosen recording work. It excludes device I/O, UI transfers, drawing and scheduling jitter.
- Arm retains 1–30 seconds subject to an estimated 16 MiB budget. The browser records input, events, left output, block-end lanes and periodic state. It reconstructs intermediate instructions from the prefix of a block. Up to 16 watched cells and four histories share the captured data. Edited caches can be evicted. A separate rolling worklet window, WASM heaps, temporary audio, browser objects and session export consume additional memory. Capture can briefly interrupt real-time audio.

## Verification and limits

[Native](../tests/rack.cpp), [WASM](../tests/studio.mjs) and [binary exchange](../tests/parity.mjs) checks cover Fixed16, Fixed32, Float32 and Float64. The CC sweep covers all 128 positions at 44.1, 48 and 96 kHz, with replay and a fine value round trip. The [Chromium test](../tests/studio.py) uses a real AudioWorklet, two simulated MIDI inputs and a virtual microphone. ASan and UBSan passed in Float32 with 32-bit phase and Fixed16 with 16-bit phase. Local sanitizer builds used non-PIE executables to avoid intermittent sanitizer startup failures in this environment.

[Arm probes](../pico/rack_probe.cpp) cross-compiled with the six-voice ensemble. The Pico Fixed16 ELF had 391,828 bytes of text and 5,704 bytes of BSS. Pico 2 Arm Float32 had 376,052 and 5,316 bytes respectively. These sizes exclude runtime heap and stack use. Neither linked the debugger, recorder or snapshot functions. The [earlier six-voice comparison](voice-bench.md) explains why per-sample interpretation still warrants board profiling. No physical MIDI device, board, audio deadline or device latency was tested.
