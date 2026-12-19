# Patchbay

**[RP2350 target and planned 8 MiB PSRAM](../orchestration/rounds/TARGET.md)** · Expose native players and VM instruments through compatible ports. Keep RAM placement and library paths out of musical routing.

**Connect a keyboard to a synth. Send the synth to a monitor and USB. Add echo only to USB.** Choose a source, choose a sink, then shape either end of the connection.

[Musical tests](SCOPE.md) · [Vocabulary](GLOSSARY.md) · [Decisions](../orchestration/REVIEW.md#decision-map) · [Lab guidance](../AGENTS.md)

## Full experiment

Build a headless, portable patchbay for **both MIDI and audio**. The `patchbay` lab uses [port 8109](../environment/labs.json) and owns the [Patchbay firmware module](../../firmware/modules/patchbay/README.md). See the [original MIDI design](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L5-L15) for virtual paths, combinations of destinations and feedback.

- Present [typed ports](../orchestration/GRAPH.md#read-the-ports) from devices, programs, native engines and reusable groups. Use one mono channel per hardware audio slot. In the [browser](../orchestration/PLAY.md#build-a-multichannel-instrument), expose different outputs of one running instrument on separate slots. Simulate USB, a second board's virtual TDM MIDI path and independent signal generators.
- Enable or disable connections individually or [together at the next tick](docs/adr/0002-separate-patching-from-processing.md#change-cables-together-at-the-next-tick). Edits generate no MIDI and add no audio fades. Deliver future signals through the current wiring. Keep unrelated routes playing.
- [Apply a move to an unplugged destination](SCOPE.md#move-to-an-unplugged-synth). Report the route as pending until its configured target returns. Send only new traffic when musical output is enabled.
- [Each audio cable is mono](docs/adr/0002-separate-patching-from-processing.md#one-audio-cable-carries-one-channel). Wire the two sides of a stereo synth independently. The player splits a source or merges signals at a sink by connecting another cable directly in the matrix.
- Attach, order and remove matching effects at the source tail before a split and the sink head after a merge. Offer the original source on request. Keep compatible cables and attached effects on a [sound change](../orchestration/docs/adr/0004-install-before-activation.md).
- [Sum audio at unity gain](docs/adr/0002-separate-patching-from-processing.md#sum-audio-at-unity-gain) before the sink chain. Leave mixing controls and limiting to processors the player adds.
- Connect a cable that closes a same-tick loop with a visible [one-tick delay](../orchestration/GRAPH.md#feedback-you-can-see). Remove the automatic delay and its contents when no longer needed. Explicit Returns keep their delay.
- Under heavy feedback, verify that the player can [invoke Panic, repair the wiring and explicitly Resume](SCOPE.md#recover-from-feedback) with the browser closed. Panic clears queued music, including Returns, and discards incoming music until Resume. Keep controls responsive. Test physical output protection separately with the device owners.
- Expose the same operations in native C++ and a WebAssembly workbench. Let a player wire an audible example, replay signals, compare what arrives and see which cables are active. A surface can indicate an unavailable route at a glance. Detailed diagnostics belong in the workbench. Run the routing tests without hardware or another lab.

Compare practical plans and costs on Pico. Follow the [independent rehearsal](SCOPE.md#independent-experiment) through its full range, including busy inputs and failures. Keep measured limits and unsupported cases visible.

## Who supplies the signals

Use simple test doubles for [DSP-VM programs](../dsp-vm/BRIEF.md) and [sequencer ports](../sequencer/SCOPE.md). They supply the messages, sound and musical timing. Adapters decode the wire formats. The [surfaces](../orchestration/PLAY.md#change-only-what-you-choose) decide how a pad, knob or screen operates the rig. The [web editor](../orchestration/PLAY.md#bring-the-workshop-with-the-instrument) can prepare composite wiring. The installed rig runs with that editor closed.

**Scope agreed · 17 December 2026.** Start with native PC and browser tests. Use simulated destinations until Jill authorizes a hardware session.
