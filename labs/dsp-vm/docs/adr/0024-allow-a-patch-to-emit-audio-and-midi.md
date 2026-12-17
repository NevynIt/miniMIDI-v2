# Let one patch process audio and emit MIDI

An author can use the same calculation in one program to shape sound and generate MIDI. An envelope follower can affect the audio output, start and release a bass note and send controller changes. A short attack and release inside a single audio block must both be expressible, even if the final envelope value is zero.

## Consequences

The program can write ordered events as it processes audio. The patchbay can deliver them after processing. An event's position in the input block and its actual delivery time are different observations.

Keep audio-only and MIDI-only programs useful. Measure the cost of each path. The choice of opcodes, event encoding and the proposed [wider rig](../../../ORCHESTRATION.md#proposed-ownership) remains open.
