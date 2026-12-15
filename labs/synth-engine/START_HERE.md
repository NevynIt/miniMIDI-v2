# First assignment: validate the starter, then build the synth lab

The selected first experiment is **synth-engine**. Its [BRIEF.md](BRIEF.md) remains the behavioral assignment; the generic starter's integer gain is not a synth architecture decision.

## Assignment to give the agent

> Read `labs/AGENTS.md`, `labs/_template/README.md`, this file, and `labs/synth-engine/BRIEF.md`. First validate and, where needed, fix the portable C++ starter, including its WASM build and real-browser workbench. Then instantiate `labs/synth-engine/` while preserving its brief, audit the pinned old synth/DSP sources, and implement the first oscillator-plus-envelope experiment with native tests and a visual, audible WASM workbench. Use the same C++ core for both targets. Work independently of the other labs. Document actual evidence, remaining limitations and lessons learned; do not integrate into firmware.

## Explicit scope for this first agent

In addition to `labs/synth-engine/**`, this assignment permits narrowly scoped reusable fixes in `labs/_template/**` and `labs/tools/new_lab.py` and its `test_new_lab.py` to validate the starter. This is the explicit exception to the parent guidance's usual single-lab write scope. Keep template fixes generic, with their own commit/evidence; keep synth behavior in the synth lab. Do not edit sibling experiments, shared labs guidance/index, root build/CI, firmware or hardware. Do not launch other agents or seed all labs.

## Milestone 0 — prove the scaffolding

Run the template's doctor, native tests, sanitizer build, pinned WASM build, native/WASM parity and actual browser smoke tests. Native preparation evidence exists; WASM/browser/Pico are not claimed verified. Check the real UI's process/reset/error/import/export path and missing-asset behavior. Fix any build/export/ES-module/heap-lifetime defects rather than using JavaScript to replace C++ or bypassing tests. Capture exact versions, commands and results. Node WASM execution is not a substitute for browser evidence.

Then, from the repository root:

```sh
python3 labs/tools/new_lab.py synth-engine
python3 labs/tools/new_lab.py synth-engine --apply
```

The copy preserves `BRIEF.md` and this handoff, refuses other collisions and resets verification evidence. Rerun the starter checks in the destination. Rename the copied project/API as appropriate and replace the disposable example. Each lab remains a standalone CMake project; no shared runtime is required.

## Milestone 1 — one note, one coherent path

Audit the exact legacy sources in the brief, especially the distinction between custom DSP wave code and the external synth wrapper. Choose a simple block-rendering API and numerical representation with reasons; the starter's Q8/int16 format is not mandatory. Do not wait for fixed-point, DSP VM, MIDI, parser or audio-buffers labs.

Implement a deterministic sine or wavetable oscillator plus an attack/decay/sustain/release envelope, sample-timed note-on/note-off, reset and rendering into caller-owned buffers. Define invalid-parameter and capacity policies; avoid allocation/blocking in the render path. Test frequency/phase, envelope timing, release/retrigger, zero-duration stages, silence, invalid inputs, multiple sample rates and equivalent results when the same event stream is rendered with different block sizes. Floating-point parity needs a stated tolerance; do not assume bit identity without testing.

The browser workbench should edit frequency, envelope, duration and sample rate; show the waveform and envelope; render deterministically; export a replayable scenario and rendered audio; and play **that actual C++-rendered buffer** at a conservative level only after a user action, with an obvious Stop control. Offline rendering comes first. Handle the browser audio context's actual sample rate correctly. No microphone, MIDI device, backend or account is required.

## Milestone 2 — grow after the first slice is verified

Continue toward the existing brief: filter with independent response checks, bounded voices and voice stealing, modulation, additional oscillators and numerical/aliasing measurements. Preserve the deterministic headless path and avoid building a general patch language or graph framework before it is needed. A later live AudioWorklet adapter is a separate step, not a prerequisite for the first useful workbench.

## Handoff

Provide runnable commands, a short architecture/API explanation, legacy retain/replace decisions, native and browser evidence, native/WASM comparison, resource observations, open risks/debt and Pico porting gaps. A Pico cross-build can be added when a pinned SDK/compiler is available; physical timing and audio validation remain separate. Update the synth README to actual status. Deliver tested increments rather than waiting to finish the entire feature catalogue.
