# Keep installation separate from choosing a sound

Jill wants to add programs to the library while retaining the current choice of instrument. Compiling a draft or installing a new version leaves the selected performance in place. The player chooses when to activate a program and where to use it.

## Consequences

When the player replaces Twin pluck with Glass in Synth 2, the slot keeps compatible MIDI and audio routes and any effects attached to the slot. Effects inside Twin pluck leave with that instrument. An echo attached to USB stays on USB. Keeping the wiring says nothing about migrating voices, private state or effect history between instruments.

On the simple hardware matrix, one audio slot presents one mono channel. A slot has no reserved bank of spare inputs or outputs. In the [browser](../../PLAY.md#build-a-multichannel-instrument), the author can assign selected outputs of a multichannel instrument to separate slots. The instrument runs once.

The [silent output example](../../../patchbay/SCOPE.md#change-the-wiring-live) applies to an existing cable on a port the setup still exposes. If a replacement sound temporarily supplies no signal there, the cable stays connected. A downstream echo can keep ringing. A [pending external destination](0003-patch-sources-to-sinks.md#a-configured-destination-can-be-pending) is a different case.

Changing just the instrument leaves the [surface configuration](../../PLAY.md#change-only-what-you-choose) alone. The APC continues to send the same CCs. A player can deliberately configure a Program Change to select both a sound and a surface setup. The Patchbay gives the message no special meaning.

Test storage and active resource limits separately. The [DSP installation design](../../../dsp-vm/docs/adr/0019-link-named-buffers-at-installation.md) links a package before activation. Preserving selection says nothing about the time a flash write takes. Measure possible audio interruptions before offering installation during a performance.
