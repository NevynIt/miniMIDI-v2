# Let a program emit MIDI with an empty input window

A program can read a changing shared value and produce MIDI even when its input contains zero messages. For example, Pulse can move a filter on an external synth while both hands are off the keyboard. Running programs only on incoming MIDI would prevent this performance.

## Consequences

Skip empty positions in the input. A zero input count alone cannot tell the host whether a program has work to do. The program chooses what to emit, and the [patchbay](0002-separate-patching-from-processing.md) delivers the result. A changing [shared value](0006-share-local-values-with-dsp.md) creates no automatic event.

Measure the idle cost on a simple pass-through program and the cost of following a changing signal. The execution mechanism and the possibility of a single patch processing audio and MIDI remain open.
