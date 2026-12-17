# DSP-VM

**Owned state.** Program state, registers and bounded audio and MIDI buffers per instance.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/dsp_vm/` |
| Placement | Base / Processing · execution placement under review |
| Control | Prepare a program and run a processing window. |
| Inputs | Declared audio inputs, ordered MIDI events and shared values. A MIDI window may be empty. |
| Outputs | Audio and ordered MIDI on the program's local ports. A sink may act without emitting a signal. |

## First experiment

Start with the [DSP-VM audio workbench](../../../labs/dsp-vm/BRIEF.md). Test how much of its assembly and execution model can serve [MIDI Signal Processing](../../../labs/dsp-vm/SCOPE.md#midi-signal-processing) and mixed programs. These extensions are under review. The [Patchbay](../patchbay/README.md) connects published ports.

## Acceptance fixture

- Compare an audio render with a native reference across different block sizes.
- Compare both split branches, pitch outside 0–127, velocity-zero Note On, channel mapping and a burst exceeding output capacity. Play one note into the [whole harmonizer](../../../labs/dsp-vm/SCOPE.md#play-c-hear-d-major). Confirm every emitted note and release.
- Check empty MIDI input, a program with no audio ports and a sink with no signal outputs. Compare the audio and emitted notes of the [voice-to-bass program](../../../labs/dsp-vm/SCOPE.md#play-the-bass-with-your-voice) with independent references.

## Related sequences

- [07 · Split and transpose MIDI to two outputs](../../../docs/firmware-atlas.html#midi-split/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/dsp_vm) · [All briefs](../../module-briefs.md)
