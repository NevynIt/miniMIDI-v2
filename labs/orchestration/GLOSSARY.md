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

**MIDI clock**

A stream of timing pulses that a **transport** can follow. An individual pulse carries no beat number or song position.

**Freewheeling**

Continuing a running **transport** at its last steady tempo after the external **MIDI clock** disappears. The two devices can drift apart.

**This is one**

A player's cue that the current moment is beat one of a new bar on the shared **transport**. A **track** marked Continue keeps its place.

**Performance preset**

A selection of routes, musical parts and sounds recalled together. Each part can be changed independently.

### Recording and arranging

**Handoff**

The point at which a destination accepts a **musical event** from the sequencer. The sound can reach the listener later.

**Track**

An independently controllable part of a performance, such as bass or percussion, with at most one active **pattern** at a time.
_Avoid_ using this term alone for an audio track when both meanings are possible.

**Arpeggiator**

A player that turns held or supplied notes into a timed succession of **musical events**.

**Note echo**

A delayed repeat of a **musical event** that can play another **instrument**.
_Avoid_ calling a repeat of recorded sound a **note echo**.

**Spill**

The continuation of **note echoes** from a hit already played and of sounding tails after normal Stop. The echoes travel through whichever connections are available when sent.

**Take**

One pass of recorded notes, control changes or sound.

**Overdub**

A continuous recording added while earlier material plays. One overdub can span several **loop passes**. The player can mute a pass or undo the entire overdub.

**Loop**

A repeating span of musical events or sound. Its duration may follow the **transport** or run independently.

**Loop pass**

One trip through a **loop** from its start to the next repeat. Muting a recorded pass silences what the player added during that trip on subsequent repeats.

**Retrospective capture**

Keeping a phrase that reached the **recording port** before the player asked to save it. The phrase can become a new **pattern** or an **overdub** on a playing pattern.

**Unmatched attack**

A recorded note start with no corresponding release in the complete performance being examined. A note that ends on the next **loop pass** has a release.

**Pattern**

An editable phrase of timed notes and controls on a **track**. It can contain a live **take**, multiple **overdubs** and step edits.

**Pattern launch**

The moment a **pattern** starts playing on a **track**. A launch can be requested in advance.

**Pattern chain**

A repeating sequence of **patterns** on one **track**. Each pattern plays for its full length before the next begins.

**Scene**

A coordinated choice of what to launch, leave running or stop across **tracks**. Several scenes can use the same **pattern**.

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
