# Audio buffering and TDM exploration

**Goal:** complete the multitrack buffering and synchronization experiment and make its operation visible under realistic simulated conditions. Follow [shared guidance](../AGENTS.md).

## Original work

Read [src](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src): `mod_DSP.h`, `hwConfig.h`, `mod_USB_Audio.cpp`, `mod_USB.cpp` and `mod_I2S_Audio.cpp`. The old code includes time-indexed audio slots and unfinished I/O/synchronization work, not an established TDM driver.

Inspect the [ref design files](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref), especially `DSP Buffers.pptx`, `MiniDSP buffers.xlsx` and `mM_Audio.pptx`. The [DSP lab's evidence](../dsp-vm/docs/original-buffers.md) points to the relevant slides, cells and firmware. Treat the [v2 TDM proposal](../../docs/firmware-research/08-tdm-peer-transport.md) as a candidate for simulation.

The [shared rehearsal](../orchestration/BUFFERS.md#across-two-picos) suggests one handoff experiment. Follow an impulse through a rotating audio track while a local modulation value persists. Leave voice allocation and effect history with DSP-VM and musical time with the sequencer.

## Full experiment

Develop producer/processor/consumer buffering, track and slot management, ownership, scheduling, latency, startup/restart, overruns/underruns and synchronization between independent clocks. Explore drift, jitter, delayed processing and recovery policies. Add logical TDM frame packing, channel mapping and sample/slot widths. Clearly distinguish temporal buffer slots from channel slots inside a TDM frame.

Build an interactive web simulator with track/buffer timelines, ownership, clock controls, TDM frame views and fault injection. Support meaningful multitrack scenarios and replayable runs, not just a ring-buffer animation.

Use the original configurations as examples while making the model extensible. Test representative data flows, wraparound, timing faults, resynchronization and framing. Explain recovered design choices, remaining limitations and the adapters needed for Pico DMA/PIO integration. PC/WASM simulation should cover the logical experiment; physical timing remains separate hardware work.
