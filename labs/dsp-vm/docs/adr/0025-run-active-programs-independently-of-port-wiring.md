# Keep a program running independently of its signal connections

A modulator can drive another patch through one shared cell. A MIDI command can invoke a native operation and produce no signal. Removing either program because it has no connected outputs would change the performance.

An author can declare zero or more named audio and MIDI ports in each direction. Assemble the names to local numbers and let the Patchbay connect the exposed ports. An active program keeps its place in the execution order even with no cables or no public signal ports.

## Consequences

- A program can process a stereo pair together. It publishes left and right on two independent mono ports for the Patchbay. One MIDI port can carry a whole chord.
- A program with no public ports can still use [shared values](0023-share-local-values-with-dsp.md). A sink can invoke a native operation exposed by the target without sending any MIDI.
- A cable edit leaves program state alone. Explicit [voice completion](0015-instrument-voices.md), deactivation and [fault handling](0013-live-fault-recovery.md) still apply.
- Compare a portless modulator with [Orbit](../../examples/modulator.rack), which declares a muted audio output. [Pulse](../../examples/pulse.rack) uses `.io 0 0` to avoid that allocation.
