# Patch sources to sinks on separate MIDI and audio pages

Jill wants the same simple action to connect a keyboard to a synth and to send that synth's sound to a computer. Expose compatible sources and sinks on two pages. Keep the wiring inside an instrument, including any conversion between sound and MIDI, with its author.

## Consequences

Use the [public port types](../../GRAPH.md#read-the-ports) to decide where a node fits. One matching input and output allow a simple chain effect. A synth exposes a MIDI sink and an audio source per output channel. The program performs the conversion. Configure composite wiring in the web editor and keep the result playable with the browser closed.

[Every audio cable is mono](../../../patchbay/docs/adr/0002-separate-patching-from-processing.md#one-audio-cable-carries-one-channel). On the simple hardware matrix, each audio slot presents one channel. The [browser](../../PLAY.md#build-a-multichannel-instrument) can assign several outputs of one instrument to separate slots. Kick and Snare can share one running kit. Stereo uses two independent cables. The musician chooses every split and merge.

Process a source chain once before branching. Ordinary connections carry that result. Offer the original signal before the chain on demand. Combine the selected signals at a sink and process its chain once. Each matrix cell controls a [connection](../../../patchbay/docs/adr/0002-separate-patching-from-processing.md). More elaborate wiring can live inside a reusable group.

### Leave the player in control of feedback

Feedback is a musical choice. A loop alone is no reason to refuse a connection or undo a group of edits. Protect the rig, keep cable changes responsive under load and make Panic easy to reach without a computer. The player must be able to recover without reading a diagnostic. The Patchbay reports the actual connections. The surface chooses their indication.

When a cable closes a loop that would otherwise feed back in the same tick, connect it and mark it as delayed. Its signal crosses on the next processing tick. A path already broken by an explicit Return needs no second delay.

When the wiring no longer needs the automatic delay, remove it and discard any messages and samples still inside it. A release can be lost, just as when pulling a cable. New signals travel through the current wiring. An explicit Return left in place keeps its one-tick delay and its contents during this edit. [Panic](0002-stop-at-handoff.md#panic-stays-engaged-until-resume) clears both kinds of delay without removing the wiring. [Test the loop and the way out](../../GRAPH.md#feedback-you-can-see) together.

### A configured destination can be pending

Apply the requested wiring even when a configured external destination is unplugged. A move from Glass to that synth disconnects Glass and leaves the new route pending. The pad pulses while the route waits. If the route is still selected when the configured destination returns, it carries new traffic under the [ordinary cable rule](../../../patchbay/docs/adr/0002-separate-patching-from-processing.md). An unrelated device cannot take over by arriving first.

Reconnecting a device can make a route available during [Panic](0002-stop-at-handoff.md#panic-stays-engaged-until-resume). Only the player's explicit Resume can reopen musical output.
