# miniMIDI performance

These are the working terms for the sequencer scope discussion.

## Language

### Playing and control

**Control surface**

A way to play or control the rig and see its state. A piano with pedals and lights, an APC and a browser can each be a control surface.

**Gesture**

An action on a **control surface** with a meaning in the current mode. One gesture may involve several keys or a pedal.

**Binding**

The association between a control source and a parameter, a **macro** or a musical action.

**Macro**

A named performance control whose value can affect several parameters, each over its own range.

**Transport**

The shared musical position, tempo and running state that synchronized parts follow.

### Recording and arranging

**Track**

An independently controllable part of a performance, such as bass or percussion.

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

### Sound

**Instrument**

A musical destination that responds to playing and control changes with sound.

**Voice**

One sounding part of an **instrument**, including its release tail.

**Audio looper**

An **instrument** or audio processor that captures and repeats sound. Its recording preserves the sound present at its **capture point**.

**Hybrid instrument**

A playable combination of sound sources or processors under shared controls. A live synth and an **audio looper** can form one hybrid instrument.
