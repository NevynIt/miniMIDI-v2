# miniMIDI performance

The [performance](../ORCHESTRATION.md) connects players, controllers, musical parts and sound. The [DSP glossary](../dsp-vm/GLOSSARY.md) defines patches, shared buffers, audio tracks and TDM slots.

## Language

### Playing and control

**Control surface**

A way to play or control the rig and see its state. A piano with pedals and lights, an APC and a browser can each be a control surface.

**Gesture**

An action on a **control surface** with a meaning in the current mode. One gesture may involve several keys or a pedal.

**Binding**

The association between a control source and a **parameter**, a **macro** or a musical action.

**MIDI Learn**

Assigning a **binding** by selecting a destination and performing a **gesture**.

**Parameter**

A named setting with a musical meaning and a range, such as filter cutoff or swing.

**Applied value**

The current setting of a **parameter** after the destination has processed the changes it received.

**Musical event**

One occurrence at a point in time, such as a key release, a new attack or a change to a **parameter**. Two identical strikes are two events.

**Automation**

A series of changes to a **parameter** or **macro** over time.

**Session**

The live view of the rig's settings, active parts and pending actions available to its **control surfaces**.
_Avoid_ using this name for a saved DSP Studio experiment in a performance discussion.

**Macro**

A named performance control whose value can affect several parameters, each over its own range.

**Transport**

The shared musical position, tempo and running state that synchronized parts follow.

**Performance preset**

A selection of routes, musical parts and sounds recalled together. Each part can be changed independently.

### Recording and arranging

**Track**

An independently controllable part of a performance, such as bass or percussion.
_Avoid_ using this term alone for an audio track when both meanings are possible.

**Arpeggiator**

A player that turns held or supplied notes into a timed succession of **musical events**.

**Note echo**

A delayed repeat of a **musical event** that can play another **instrument**.
_Avoid_ calling a repeat of recorded sound a **note echo**.

**Spill**

The continuation of **note echoes** from a hit already played and of sounding tails after their source stops.

**Take**

One pass of recorded notes, control changes or sound.

**Overdub**

A new **take** added while earlier material plays.

**Loop**

A repeating span of musical events or sound. Its duration may follow the **transport** or run independently.

**Pattern**

An editable phrase of timed notes and controls on a **track**. The same phrase can come from a live **take** or step editing.

**Scene**

A coordinated selection of **patterns** or **loops** across **tracks**.

**Capture point**

The place in the musical path where a **take** is recorded. A held chord, the arpeggio it generates and the rendered sound are three different choices.

**Recording port**

The single input the sequencer recorder listens to. Its **musical events** can come from one source or several routed together.

### Sound

**Instrument**

A musical destination that responds to playing and control changes with sound.

**Voice**

One sounding part of an **instrument**, including its release tail.

**Audio delay**

A sound effect that repeats earlier audio. Its repeats retain the sound that entered the effect.

**Audio looper**

An **instrument** or audio processor that captures and repeats sound. Its recording preserves the sound present at its **capture point**.

**Hybrid instrument**

A playable combination of sound sources or processors under shared controls. A live synth and an **audio looper** can form one hybrid instrument.
