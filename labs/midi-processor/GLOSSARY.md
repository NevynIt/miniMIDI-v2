# MIDI patchbay and filters

These terms describe the player's connections between instruments, controls and recorders. See also the [performance glossary](../orchestration/GLOSSARY.md), [DSP vocabulary](../dsp-vm/GLOSSARY.md) and [USB vocabulary](../usb-descriptors/GLOSSARY.md).

## Language

**Port**

A point where a device or part of the rig sends or receives events. An internal recorder can have an input port even with no hardware attached.

**Patchbay**

The set of connections between **ports** in a rig. One output can feed several inputs and several outputs can feed one input.

**Route**

A connection from an output **port** to an input **port**. The **patchbay** delivers the messages sent through that connection unchanged.

**MIDI Signal Processing (MSP)**

Processing a performance as ordered MIDI messages. Examples include generating a chord, changing velocity and selecting an output **port**.

**MIDI filter**

A programmable part of the rig with its own input and output **ports**. Its program can emit messages from incoming events, its playing state or a **shared value**, even during an empty **processing window**. A note of identical pitch at its input and output represents two distinct events.
_Avoid_ using “filter” on its own when a sound processor such as a low-pass filter is also in the discussion.

**Passthrough**

A behaviour of a connected **MIDI filter** that emits a matching message for each incoming message. The filter still receives the performance.

**Disconnected input**

An input **port** with no incoming **route**. There is no message delivery on that input. A musician can separately patch the source directly to an instrument.

**Processing window**

An interval of performance time whose ordered messages a **MIDI filter** can consider together before emitting its first result. Several messages can occur at the same instant. An empty window has no incoming MIDI messages.

**Shared value**

A current setting or measurement that a **MIDI filter** and a DSP patch deliberately share on one device. For example, the number of held keys can control how bright an instrument sounds.

**Filter chain**

Two or more **MIDI filters** connected through the **patchbay**. Each filter can also have other inputs and outputs.

**Recording port**

The one input **port** the sequencer recorder listens to. Several **routes** can feed it at once.

**Gate**

The active interval between a note's attack and release. In a harmonizer, one input gate can control several independently emitted output notes, even when none shares the input pitch. An instrument may keep sounding after release.

**Ruleset**

A collection of rules that match incoming events or the current playing state and specify the actions to take. Several rules can respond to one event.

**Applied value**

The setting a destination has accepted after processing the changes it received. For example, Glass maps a controller movement into its own range for Colour.

**Direct call**

An operation on a module through its own API. The call itself travels through no MIDI **port**.
