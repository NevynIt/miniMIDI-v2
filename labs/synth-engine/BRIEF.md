# Synth engine

> **Retired as an independent lab.** Preserved for reference. See the [active assignments](../README.md#experiments).

**Role in the shared design.** Use this experiment for reference sounds, operator development and comparisons. [DSP-VM owns the instrument runtime](../dsp-vm/docs/adr/0016-synthesis-in-patches.md), including synthesis and sound effects. The original standalone experiment below supplies reference material for [the shared performance](../ORCHESTRATION.md#midnight-glass).

**Goal:** complete and expand Jill's synthesis work into a usable C++ engine and an interactive browser synth. Recover the breadth already explored, then connect it into instruments rather than stopping at an oscillator-and-envelope demo. Follow [shared guidance](../AGENTS.md).

## Build on the original

Start in [src/dsp](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp): `wave_builtin.h`, `wave_logic_builtin.h`, `wave_mod.h`, `envelope.h`, `wave_Filter.h`, `iir.*`, tables and fixed-point helpers. Read [mod_DSP.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.cpp) and [mod_USB_Audio.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp) for existing compositions and tests. [mod_Synth.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Synth.cpp) wraps a separate external synth; distinguish it from the custom DSP work.

## Full experiment

Recover and develop periodic/wavetable/noise oscillators, harmonic and inharmonic/formant synthesis, envelopes, gain/mixing, modulation and RBJ/biquad filters. Complete voice and instrument handling: note lifecycle, polyphony, parameter changes, reusable patches/presets and useful combinations of the primitives. Retain efficient numerical code where sound and explain material changes. Choose the internal architecture; a separate VM or MIDI lab must not hold up the synth.

The web app should let Jill play and edit instruments, explore modulation and filters, inspect waveforms/spectra/envelopes, compare examples, and save/reload useful settings or rendered audio. Play the actual C++ output, with explicit playback and a stop control.

Exercise the feature set and representative instruments, including timing, numerical behavior, voice lifecycle and native/WASM consistency. Explain what came from the original code, how the pieces connect, and what remains for Pico use. A single correct note is progress, not completion; the result should support broad hands-on exploration of the synth.
