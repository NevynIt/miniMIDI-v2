# MIDI routing

These terms describe the player's connections between instruments, controls and recorders. See also the [performance glossary](../orchestration/GLOSSARY.md) and [USB vocabulary](../usb-descriptors/GLOSSARY.md).

## Language

**Port**

A point where a device or part of the rig sends or receives events. An internal recorder can have an input port even with no hardware attached.

**Route**

A path from a source to a destination. A route can select or change the events that travel along it.

**Recording port**

The one input **port** the sequencer recorder listens to. Several **routes** can feed it at once.

**Ruleset**

A collection of rules that match incoming events or the current playing state and specify the actions to take. Several rules can respond to one event.

**Applied value**

The setting a destination has accepted after processing the changes it received. For example, Glass maps a controller movement into its own range for Colour.
