# Audio buffering and TDM-model lab

**Status:** Brief only; no lab implementation or verification yet.  
**Owned directory:** `labs/audio-buffers/`  
**Shared requirements:** [../AGENTS.md](../AGENTS.md)

## Objective

Make audio-buffer ownership, scheduling, latency, and synchronization explicit and testable under virtual time. Recover the old time-indexed buffer idea, then investigate a separate logical TDM frame model. Browser simulations must not be presented as validation of physical PIO, DMA, codec, or bus timing.

## Legacy evidence and starting points

Baseline: original miniMIDI commit `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`.

- [mod_DSP.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.h) and [hwConfig.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/hwConfig.h): a `buffers[track][slot][sample]` store, time-derived slot selection, and a configuration of 10 tracks, 8 temporal slots, 48 samples per 1 ms slot at 48 kHz, with 16-bit samples.
- [mod_USB_Audio.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp) and [mod_USB.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB.cpp): producer/consumer slot offsets and USB synchronization work, including unfinished resynchronization notes.
- [mod_I2S_Audio.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_I2S_Audio.cpp): largely placeholder methods and commented startup calls, not an established TDM driver.

Additional source material to inspect: [DSP Buffers.pptx](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref/DSP%20Buffers.pptx), [MiniDSP buffers.xlsx](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref/MiniDSP%20buffers.xlsx), and [mM_Audio.pptx](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref/mM_Audio.pptx). Their contents were not reviewed when preparing this scaffold; do not infer them from filenames.

The existing [v2 TDM proposal](../../docs/firmware-research/08-tdm-peer-transport.md) is optional later integration context, not a validated legacy implementation or permission to change firmware contracts.

## Scope and boundaries

Model producer/processor/consumer ownership, publication and release, block sequence numbers, deadlines, latency, underruns, overruns, and reset/restart. Distinguish **temporal buffer slots** from **channel slots within a TDM frame** in both API and UI.

Inject virtual clocks and deterministic scheduling. Simulate independent clock drift, jitter, service delays, dropped callbacks and resynchronization. Define what happens when data is missing or late; do not conceal errors by silently repeating, dropping, or inventing samples. Drift correction policy must be explicit; a full resampler is not required for the initial experiment.

Add logical TDM packing/unpacking with configurable channel count, slot width, valid sample width and channel mapping. State byte order and sign-extension rules. Keep this independent of a particular codec, PIO program, DMA engine, browser timer, or actual bus waveform.

## First working slice

Reproduce the legacy 48 kHz / 1 ms / 8-slot configuration in a deterministic C++ simulator. Feed tagged counter samples through one producer and consumer, then inject one delayed service event. Show ownership and the resulting error in native tests and an animated WASM timeline. Add multi-clock and TDM cases incrementally.

## Web workbench

Show tracks versus time, slot ownership, block IDs, fill levels, latency, clock drift and error counters. Provide pause/step, speed control, clock settings and fault injection. Offer a separate TDM frame/channel view. Export seed, configuration, event schedule and expected trace for headless replay; animation speed must not control simulation correctness.

## Acceptance checks

- Wrap-around, startup priming, reset, stream restart, capacity exhaustion, stale consumers and delayed producers.
- No premature buffer reuse, duplicate consumption, silent overwrite or channel cross-talk in the supported ownership model.
- Independent reference traces for sustained drift and injected delays; resynchronization reports its discontinuities.
- Exact native/WASM agreement for tagged samples, ownership transitions, counters and logical timestamps.
- TDM golden vectors covering sample/slot-width differences, signed extremes, channel permutations and malformed frames.
- Long virtual runs and timestamp rollover cases without relying on real-time sleeping.

## Pico handoff and completion

Document fixed memory sizing, DMA alignment/lifetime assumptions, callback contracts, interrupt/main-loop or multicore publication requirements, and the difference between sequential model correctness and real concurrent implementation. Supply a target validation checklist rather than an untested driver. Explicitly reserve physical clock accuracy, ISR load, DMA handoff, cache/barrier requirements where applicable, and codec framing for later hardware work. Apply the shared completion requirements.
