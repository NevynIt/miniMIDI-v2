# Let a program inspect the whole window, including an empty one

A filter program may inspect every ordered message in its current processing window before emitting anything. This lets an author play just the highest of three incoming attacks without first sounding the lower two. A program can still process the messages in order as they appear.

## Consequences

The same attacks grouped into different windows can produce different music. Preserve timing, order and window boundaries when reproducing a filter run in the workbench. A [MIDI take](../../../sequencer/SCOPE.md#what-belongs-here) still contains the events that reached its port.

### No incoming messages

The program may emit MIDI with an input count of zero. For example, Pulse can move a filter on an external synth while both hands are off the keyboard. Running programs only on incoming MIDI would prevent this performance.

Skip empty positions in the input. The program chooses when to send a message. A [shared write](0023-share-local-values-with-dsp.md) alone creates none. Compare the idle cost of passthrough with a program following Pulse in the [window experiment](../../SCOPE.md#run-with-no-incoming-notes). A [mixed patch](0024-allow-a-patch-to-emit-audio-and-midi.md) can also respond to sound.
