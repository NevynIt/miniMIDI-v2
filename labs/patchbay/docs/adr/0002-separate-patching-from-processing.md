# Connect ports independently of the programs they serve

One [Patchbay](../../../orchestration/docs/adr/0003-patch-sources-to-sinks.md) connects compatible sources and sinks on the MIDI and audio pages. It places ordered effects at source outputs and sink inputs, enables and disables routes, and provides explicit delayed Returns. Programs, native engines and hardware adapters supply the ports.

Jill wants pulling a matrix connection to work like pulling a MIDI cable. The patchbay forwards each message unchanged through the connections active when it routes that message. A connection edit generates no MIDI, retains no note destinations and schedules no cleanup or echoes.

## Consequences

Later messages follow the current wiring. A Note Off or pedal release may reach another instrument or none at all. The original instrument may keep sounding. Reconnecting sends no replay. Events already accepted downstream stay there.

Removing an [automatic feedback delay](../../../orchestration/docs/adr/0003-patch-sources-to-sinks.md#leave-the-player-in-control-of-feedback) discards only what is waiting in that delay. [Panic](../../../orchestration/docs/adr/0002-stop-at-handoff.md#panic-stays-engaged-until-resume) clears all musical traffic in the Patchbay and discards new musical input until Resume. Normal Stop leaves the wiring and its delays alone.

### Change cables together at the next tick

A caller can request a single connection change or several together. Apply an accepted edit at the start of the next local [processing tick](../../../orchestration/BUFFERS.md#one-processing-tick). A left/right swap goes straight from the old wiring to the new wiring. The player never hears a temporary merge or a gap between the individual changes.

Audio switches immediately at that boundary. A discontinuity can click. A player who wants a fade can add a fader or crossfade processor. The Patchbay adds no ramp or wait for a zero crossing. [Check the samples on both sides of the edit](../../SCOPE.md#change-the-wiring-live).

### One audio cable carries one channel

Every audio cable is mono. A stereo synth offers separate left and right outputs. Connecting left leaves right untouched. A player can wire either side to any compatible sink, including two different destinations for the two sides. The Patchbay never infers a split or a merge from a channel label or a neighbouring connection.

The second cable is the whole operation. Connect another sink to the same source to split it. Connect another source to the same sink to merge them. Both work directly in the matrix without adding a splitter or mixer. Each cable can be removed independently.

The [stereo rehearsal](../../SCOPE.md#wire-the-left-and-right-sides) tests each side independently. An instrument can process both channels together internally. USB and TDM can carry several channels on one physical link.

### Sum audio at unity gain

When the player deliberately routes several signals to the same mono sink, add them at unity gain before the sink chain runs. Adding a silent microphone leaves the synth at the same level. The player can insert a mixer or limiter deliberately. The Patchbay never divides by the number of sources or inserts a limiter.

The sum can exceed the range of a physical output. [Test the signal entering the chain](../../SCOPE.md#hear-the-room-in-both-places-the-echo-only-on-usb) separately from the signal leaving the device.

### The whole harmonizer belongs to the program

A MIDI filter can have several inputs and outputs. Its program chooses every emitted message and its own output port. Even C in a C–E–G chord is a new output. An implicit dry path would double C or leak it into a D major chord. A connected passthrough program can remember a held C. A disconnected input misses it.

The [harmonizer rehearsal](../../../dsp-vm/SCOPE.md#play-c-hear-d-major) uses the input gate to start D, F♯ and A. When C off reaches the program it releases those notes through the outputs it used. Changing the program's selection among still-connected outputs can preserve that relationship. Cutting the cable removes the delivery path. Keep this musical logic in the filter language.
