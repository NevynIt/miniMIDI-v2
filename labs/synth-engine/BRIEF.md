# Synthesis and DSP primitives lab

**Status:** Brief only; no lab implementation or verification yet.  
**Owned directory:** `labs/synth-engine/`  
**Shared requirements:** [../AGENTS.md](../AGENTS.md)

## Objective

Turn the oscillator, modulation, envelope and filter experiments into an understandable, reusable C++ synthesis library. Prioritize numerical behavior, event timing and composability over a large instrument catalogue. The result should be useful without the DSP VM, Lua, or miniMIDI firmware.

## Legacy evidence and starting points

Baseline: original miniMIDI commit `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`.

- [wave_logic_builtin.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/wave_logic_builtin.h), [wave_builtin.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/wave_builtin.h), and [wave_mod.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/wave_mod.h): multiple generations of waveform and modulation abstractions to compare, not all assumed compatible.
- [envelope.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/envelope.h), [wave_Filter.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/wave_Filter.h), and [iir.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/iir.cpp): envelope and filter starting points.
- [mod_USB_Audio.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp): a test path combining harmonic/inharmonic generators, envelopes, filtering and encoder-controlled parameters.
- [mod_Synth.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Synth.cpp): a separate wrapper around an external synth. Do not confuse that dependency with the custom DSP implementation; audit its license before reuse.

## Scope and boundaries

Provide a block-rendering API, explicit sample format/rate, resettable oscillator and envelope state, gain/mixing, modulation connections, a bounded voice model, and a small documented filter set. Start with sine/wavetable, simple periodic waves, seeded noise, an envelope, and one biquad path. Add formant or harmonic composition after the basic model is verified.

Define sample-offset event timing, parameter changes, note release/retrigger, voice stealing, clipping and invalid-parameter policies. Expose capacities and distinguish setup from rendering. Include a reference numerical path for optimized or fixed-point variants. Aliasing, coefficient-update artifacts, and stability limits must be measured and disclosed rather than hidden behind a good-sounding demo.

No dependency on real MIDI ports, USB audio, a sequencer, Lua, the DSP VM, a patch compiler or a browser audio clock. Use local event fixtures and native operators. A full DAW, sampler, effect suite and graphical patch language are out of scope initially.

## First working slice

Render a deterministic note through one oscillator and envelope into a caller-owned buffer. Test it natively, compile it to WASM, display its waveform, and allow explicit low-volume playback of that same buffer. Add a filter, a small multi-voice fixture, and modulation incrementally.

## Web workbench

Provide oscillator/modulation controls, envelope curves, waveform and spectrum views, filter response, voice state, event injection and offline render/export. Display actual engine output and parameters. Begin with offline deterministic rendering; optional live playback is a separate adapter and must account for the actual browser sample rate and callback block size. Audio begins muted and has an obvious stop control.

## Acceptance checks

- Frequency/phase and envelope timing vectors at multiple sample rates and block sizes.
- Block-splitting invariance for the same sample-timed event stream, with explicit numerical tolerances where necessary.
- Reset/retrigger, zero-time envelope segments, repeated notes, voice exhaustion/stealing, stop, and release completion.
- Seeded noise reproducibility, independent voice state, mixing headroom and defined saturation/clipping.
- Filter impulse/frequency-response comparison against an independent reference, invalid coefficients/parameters, and parameter changes during processing.
- Native/WASM output parity and documented aliasing/error measurements; listening alone is not acceptance.
- No allocation or blocking work during the bounded render path; benchmark several voice and block configurations separately from UI overhead.

## Pico handoff and completion

Document per-voice/per-node state, tables, stack/heap use, numerical tradeoffs, processing bounds and the I/O adapter still needed. Identify which primitives could later be exposed as DSP VM operations without requiring that integration now. Separate browser playback quality and host speed from target performance. Complete the shared evidence and documentation requirements.
