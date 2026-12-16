# DSP-VM scope review

## What makes the experiment convincing?

| Question | Answer |
|---|---|
| What would a DSP engineer add? | Reproduce a live glitch at the same sample, find its cause, and keep the recording as a regression test. |
| What is the raw evidence? | Jill’s original instruction words, wave operators and test inputs. For a live run, the samples entering the VM, program, starting state and timed events. |
| Which methods and tools? | Use impulses, sweeps and captured audio. Subtract reference renders, vary block boundaries, inspect spectra, exercise the browser with Playwright and run malformed programs under C++ sanitizers. |
| What proves it? | Known impulse positions and amplitudes, independent native reference output, matching replay traces, and measurements of memory, render time and missed audio deadlines. |

## Agreed implementation prompt

Complete the entire [DSP-VM brief](BRIEF.md) under the [lab guidance](../AGENTS.md). Build on Jill’s original code and notes at [0554c951](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5). Use the same portable C++ engine on PC and in the browser. Preserve attribution and explain what changed.

Follow the [agreed design decisions](docs/adr/). Demonstrate a program built from arithmetic, reuse it alongside a native operator, route independent inputs and outputs with mono and stereo presets, and edit during playback. Verify that a broken draft leaves the active sound intact and that the versioned program travels from browser to PC.

Make these sessions work end to end.

- **Play.** Edit and assemble a pluck that combines a native wave and scripted behaviour. Inspect operators from an automatically generated signal-flow diagram. Hear attack and release. Save editable source, a portable compiled program and a session separately. Reload the program on PC and inspect its disassembly.
- **Control.** Give a numbered cutoff register a name, range, unit and default. Confirm the direct operand in disassembly. Drive it from a generated control, a simple simulated MIDI surface with configurable CC bindings and optional browser MIDI input. Test the CC path on PC without a browser. Publish a level for a surface meter. Demonstrate modulation by varying the index of a bounded indirect lookup.
- **Process.** Choose a live input device, loop a WAV or use a generated signal. Try distortion, voice modulation and feedback delay. Compare dry, wet and bypass by ear, waveform and spectrum. Record and export WAV.
- **Investigate.** Capture a click inside a running delay at a breakpoint while playback continues. Rewind, replay, step through source and instructions, inspect registers and buffers, fix the fault and compare the same passage. Verify that observation leaves sound unchanged. Try a compatible edit during an echo and compare with a clean restart.
- **Recover.** Try malformed code, a bad buffer index and an endless loop. Bound the work, retain the fault context and highlight the failing instruction. Mute failed generators and bypass failed effects where safe.

Prototype choices an experiment can settle, including numeric representation and dispatch granularity. Compare the same sounds, event timing and workloads. Recommend and implement the option supported by measurements. Reserve product and preference choices for the user.

Test the full instruction set. Compare PC, WASM and independent references with explicit tolerances. Report actual results, skipped checks and limits. Distinguish VM work limits from audio deadlines and measured host behaviour from future Pico performance.
