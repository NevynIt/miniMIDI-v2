# Patchbay

Terms for connecting a rig. See the [performance glossary](../orchestration/GLOSSARY.md) for sources, sinks, chains, slots and Returns and the [DSP-VM glossary](../dsp-vm/GLOSSARY.md#midi-signal-processing) for what happens inside a MIDI program.

## Language

**Patchbay**

The part of the rig that connects compatible MIDI or audio **ports**, attaches ordered effects to either end and provides deliberate feedback paths.

**Port**

A named input or output for a particular kind of signal. An audio port carries one channel. A MIDI port can carry a whole chord.

**Route**

A connection between an output **port** and a compatible input **port**. An audio cable carries one mono channel. A MIDI route retains no note history.

**Wiring edit**

One or more changes to **routes** that the caller requests together. Swapping the left and right connections in one move is a single edit.

**Delayed route**

An active **route** with an automatic delay of one processing tick for as long as it needs to break a feedback loop.

**Pending route**

A selected **route** waiting for its configured destination to become available. An active **route** carrying silence still has a destination.

**Split**

Two or more **routes** from one source to different sinks. For example, a microphone can feed the left and right monitors.

**Merge**

Two or more **routes** from different sources to one sink. Audio contributions meet at **unity gain**.

**Unity gain**

An audio **route** contributes its signal at its original level. Two identical signals arriving together add to twice the amplitude.

**Original source**

The signal before any effects attached to the source. A player can select it independently of the processed signal.

**Insert**

An effect placed in a chain through one input and one compatible output of the same kind. A harmonizer can be a MIDI insert even when one key produces many notes.

**Disconnected input**

An input **port** with no incoming **route**. There is no message delivery on that input. A musician can separately patch the source directly to an instrument.
