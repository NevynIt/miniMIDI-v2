# miniMIDI performance

The [performance](../ORCHESTRATION.md) connects players, controllers, musical parts and sound. The [DSP glossary](../dsp-vm/GLOSSARY.md) defines patches, shared buffers, audio tracks and TDM slots.

## Language

### Patching a rig

**Graph**

The arrangement of **nodes** and connections that describes a playable rig.

**Node**

A part of a **graph** with a musical or technical role. An instrument, sequencer, microphone input or shared resource can each be represented by a node.
_Avoid_ confusing a graph node with a physical board in a discussion about several devices.

**Port**

A named point where a **node** receives or supplies a particular kind of signal or data. On the **Patchbay**, each audio port carries one channel.

**Path**

One way to reach a **port**. If the same instrument appears through two paths, a player can switch paths without adding a second instrument or playing a note twice.

**Patchbay**

The part of the rig that connects compatible **ports**, attaches **source chains** and **sink chains**, and provides **Returns**.

**Source**

A **port** that offers MIDI or audio to the player for routing. A keyboard supplies notes. An instrument can supply sound.

**Sink**

A **port** that receives MIDI or audio. A stereo synth can have one MIDI sink and two audio **sources**.

**External MIDI cable**

A MIDI stream at the boundary of the rig. Each cable has its own sixteen numbered MIDI channels.

**Internal MIDI cable**

A single stream of events in the **Patchbay**. It carries no external channel number.

**MIDI channel map**

The connections between channels of an **external MIDI cable** and **internal MIDI cables**. The input map selects streams for the rig. The output map assigns destination channels.

**System connection**

The separately routable part of an **external MIDI cable** for messages without a channel, including Clock, Start, Continue and Stop.

**MIDI Thru**

A direct connection from one **external MIDI cable** to another that preserves all sixteen channel numbers.

**MIDI merge**

Several streams meet at one **sink**. The receiving instrument sees the events in order. If two keyboards play the same note on the same channel, the merged stream carries both attacks without identifying either keyboard. Separate input **ports** keep the streams distinct. See [DSP decision 26](../dsp-vm/docs/adr/0026-preserve-short-midi-messages-for-programs.md).

**Source chain**

An ordered series of processors that shapes a **source** before its signal branches to several destinations. A player can also choose the original signal before the chain.

**Sink chain**

An ordered series of processors that shapes the combined signal entering one **sink**.

**Instrument slot**

A place in the rig, such as Synth 2, with an assigned **instrument** and its own routes. A slot can keep its assignment while the instrument is unloaded. Each hardware audio slot presents one mono channel, and several slots can present different outputs of one **instrument**.

**Fixed polyphony**

An instrument has its own voice limit. At that limit it can replace only one of its own voices.

**Shared polyphony**

Participating instruments can reclaim voice capacity from one another. A new piano note might cut short a pad note.

**Hybrid polyphony**

Each participating instrument has a guaranteed minimum number of voices. The instruments share the remaining capacity.

**Group**

A collection of connected **nodes** that can itself be used as a **node**, including inside another group. The author chooses which **ports** and controls to expose.

**Routing matrix**

A view of a rig in which each intersection connects a **source** to a **sink**. MIDI and audio have separate pages. A whole **group** can appear through its exposed connections.

**Processing tick**

One interval of local performance processing. It can contain several audio frames and many ordered **musical events**.
_Avoid_ using “frame” for the whole tick or confusing it with a beat of the **transport**.

**Return**

A visible **sink** and **source** pair for deliberate feedback. Its source carries what entered its sink one **processing tick** earlier, even after the feedback loop opens.
_Avoid_ confusing a Return with an audio input coming back from external hardware.

### Playing and control

**Panic**

An emergency state in which the **Patchbay** clears waiting music and discards incoming music while the rig remains available for control and editing.

**Resume**

The player's explicit action to leave **Panic** and pass fresh musical signals through the current wiring.

**Direct call**

A request made straight to a part of the rig. The request travels through no MIDI **port**.

**Control surface**

A way to play or control the rig and see its state. A piano with pedals and lights, an APC and a browser can each be a control surface.

**Gesture**

An action on a **control surface** with a meaning in the current mode. One gesture may involve several keys or a pedal.

**Latched route**

A connection that stays in its selected state when the player releases the control.

**Audition**

A temporary change the player can try and release or choose to keep.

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

An explicit choice of settings to recall together, such as a sound and a **control surface** configuration. Each part can also change independently.

**Boot performance**

A saved performance the player explicitly chooses for recall at startup. It supplies the chosen sounds, music and routing. A normal save leaves that choice alone.

**Worker update**

A change to the software on a board that contributes processing to the rig. The new version can be transferred and checked before the player authorizes activation.

**Drum bank**

A selection of drum sounds available together on a **control surface**. Several pads can play the same sound at different velocities.

### Recording and arranging

**Armed**

Ready to record into a chosen destination when the selected start condition occurs. A player can arm a stopped song and still play live.

**First note**

A recording start option in which the first qualifying attack at the **recording port** sets beat one and belongs to the **take**.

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

**Song**

A playable arrangement of **tracks**, **patterns** and musical changes that a player can select as a whole. Loading a song prepares it for the player to start.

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
