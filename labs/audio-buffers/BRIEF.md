# Audio buffering, physical TDM and inter-board messaging

**[RP2040 and RP2350 are both application targets](docs/adr/0001-support-both-picos.md)** · Keep time-critical blocks in internal SRAM. Compare internal memory on both targets, the planned 8 MiB PSRAM on RP2350 and local SD where fitted. Explore indexed sample reads and long tape loops. Protect the original sound libraries and use only separate scratch files for recording.

**Goal:** complete the multitrack buffering and synchronization experiment and make its operation visible in simulation and across physical boards. Follow [shared guidance](../AGENTS.md).

[Architecture interview](INTERVIEW.md) · [Glossary](GLOSSARY.md) · [R02 listening bench](README.md) · [Three-board measurements](docs/results/README.md)

## Original work

Read [src](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src): `mod_DSP.h`, `hwConfig.h`, `mod_USB_Audio.cpp`, `mod_USB.cpp` and `mod_I2S_Audio.cpp`. The old code includes time-indexed audio slots and unfinished I/O/synchronization work, not an established TDM driver.

Inspect the [ref design files](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref), especially `DSP Buffers.pptx`, `MiniDSP buffers.xlsx` and `mM_Audio.pptx`. The [DSP lab's evidence](../dsp-vm/docs/original-buffers.md) points to the relevant slides, cells and firmware. Treat the [v2 TDM proposal](../../docs/firmware-research/08-tdm-peer-transport.md) as a candidate for simulation and bench validation.

The [shared rehearsal](../orchestration/BUFFERS.md#across-two-picos) suggests one handoff experiment. Follow an impulse through a rotating audio track while a local modulation value persists. Leave voice allocation and effect history with DSP-VM and musical time with the sequencer.

## Full experiment

Develop producer/processor/consumer buffering, track and slot management, ownership, scheduling, latency, startup/restart, overruns/underruns and synchronization between independent clocks. Explore drift, jitter, delayed processing and recovery policies. Add logical TDM frame packing, channel mapping and sample/slot widths. Clearly distinguish temporal buffer slots from channel slots inside a TDM frame.

Build an interactive web simulator with track/buffer timelines, ownership, clock controls, TDM frame views and fault injection. Support meaningful multitrack scenarios and replayable runs, not just a ring-buffer animation.

Use the original configurations as examples while making the model extensible. Test representative data flows, wraparound, timing faults, resynchronization and framing. Explain recovered design choices, remaining limitations and the adapters needed for Pico DMA/PIO integration. Use PC/WASM for repeatable logical tests and measure the physical link independently.

## Physical transport and messages · port 8104

Own the wire protocol and runtime data path between boards. [Stack Boot](../stack-boot/BRIEF.md) discovers nodes and allocates resources. Describe the clocks, lanes, slots, DMA, PIO and memory you need. Accept a verified assignment and epoch, report readiness and link faults, and release shared outputs on loss of assignment or sync. Keep codec traffic distinct. Start with one writer per lane.

Carry PCM alongside framed MIDI, commands, replies and health messages. Define addressing, ordering, timestamps, fragmentation, bounded queues, priority and backpressure. Exercise bursts, missing fragments, late releases and peer resets without starving audio. Trace messages and PCM in the simulator, including the [cross-board rehearsal](../orchestration/BUFFERS.md#across-two-picos).

Use an assigned bench to test physical transmit and receive, frame alignment, clock drift or loss, contention prevention and restart. Compare captured patterns, latency, jitter, underruns and resource cost under load with the model. Record the board profile, wiring and measurement method. Use simulated peers for the standalone Pico demos.
