# DSP virtual machine

The DSP-VM lab covers authoring, playing and inspecting audio, [MIDI](#midi-signal-processing) and mixed programs.

## Language

**DSP program**
A reusable set of audio instructions and entry points. It can implement a sound from arithmetic or combine **native operators** and **scripted operators**.

**Patch**
A playable arrangement of **native operators** and **scripted operators** with their parameters, connections and buffers.

**Patch instance**
One running copy of a **patch** with its own **register bank**, parameters and private state.

**Complex patch**
A group of **patch instances** that run as a single **patch**. Its compiled package is self-contained. Its instances communicate through **shared buffers** and run in declaration order within each phase.

**Instrument**
A musical destination with a **patch**, a **polyphony** limit, a **voice allocation** policy and a defined connection from each **voice** to its controls.

**Voice**
One place in an **instrument** for a note and its release tail. Each voice has its own **patch instance**, which can itself contain several parts.

**Polyphony**
The maximum number of simultaneous **voices** in one **instrument**.

**Voice allocation**
The rules an **instrument** uses to assign notes to **voices**, including what happens when every voice is occupied.

**Installed patch**
A **patch** stored on a device with **linking** complete. It remains available when it leaves the **active set**.

**Active set**
The ordered selection of **installed patches** running together on a device. Several **complex patches** can be active at once.

**Activation**
Starting a selection of **installed patches** with the storage needed by their running instances.

**Register bank**
The private registers of one running **DSP program**. Operators within that program can share a register, and each **voice** has its own bank.

**Register group**
A named, ordered sequence of adjacent registers in one **register bank**. A group can hold an oscillator’s phase and increment or an envelope’s parameters.

**Scripted operator**
A **DSP program** used inside another **DSP program**.

**Channel**
One stream of samples within an audio input or output. A stereo signal has two channels.

**Audio frame**
One sample instant across all **channels**. A stereo frame contains a left sample and a right sample.

**DSP cycle**
One **audio frame** of progress across all running **patches** on the same audio clock. The number of instructions in a cycle can vary.

**Audio block**
A group of consecutive **audio frames** processed together.

**Device buffer map**
The inventory of numbered buffers on one device, including each location and its **buffer capacity**.

**Buffer capacity**
The total number of cells a buffer can hold.

**Buffer requirement**
A named description of the storage a **patch** needs, including capacity, access, sharing and any required or preferred location.

**Linking**
Resolving named **buffer requirements** into a device-specific plan at installation. The same plan can be used across several **activations**.

**Buffer window**
A consecutive range of cells within a buffer. Index zero in the window denotes the first cell at its chosen offset.

**Private buffer**
A buffer local to one running **DSP program**. Two parts of the same **voice** can each have a private buffer with the same name.

**Instrument buffer**
A buffer common to the parts and **voices** of one **instrument**. Another instrument using the same name has an independent buffer.

**Shared buffer**
A buffer that **patches** on one device explicitly use in common by name. Two **patches** using the same cell of that buffer share its value.

**Lookup table**
An ordered set of samples of a waveform or function. Interpolation estimates values between samples.

**Stored delta**
The difference from one **lookup table** sample to its neighbour, stored alongside the first sample. A periodic table pairs the last sample with the first.

**Shared table**
Read-only data that several **patch instances** can use in common, such as a waveform or a sequence of precomputed function values.

**Wavetable bank**
An ordered collection of equal-length **buffer windows**, each supplying one waveform. Phase selects a position within each waveform and morph position selects a blend between neighbours.

**Persistent buffer**
A buffer whose cells retain their values across **audio blocks** until overwritten or cleared.

**Streaming buffer**
A buffer whose current samples advance with the audio timeline while its buffer number stays the same.

**Audio track**
A stream of samples available to the DSP through a numbered buffer. An audio device can supply or consume a track.

**Time slot**
One interval of an **audio track** held in a rotating buffer.
_Avoid_ using this term for a **TDM slot**.

**TDM frame**
One complete round of time-division multiplexed data across the lanes of an audio bus.

**TDM slot**
One word position on a particular lane within a **TDM frame**.
_Avoid_ using this term for a **time slot** in an **audio track**.

**TDM route**
A connection from an output **audio track** on one device to an input **audio track** on another through an assigned **TDM slot**.

**Draft**
The version of a **DSP program** being edited.

**Active program**
The version of a **DSP program** currently processing audio. It can keep playing while the **draft** changes.

**Parameter**
A named, externally controllable value of a **DSP program**, with a range, unit and default. Its meaning is independent of the **control surface**.

**Control surface**
A physical or software interface for changing **parameters**, such as a hardware knob bank or the browser workbench.

**Binding**
A mapping from a control source to a **parameter**. For example, a MIDI Control Change message can set filter cutoff.

**Register alias**
An additional name for an existing register in the same **register bank**. Both names refer to the same value.

**Indirect register**
A reference to a parameter or a region of a buffer. An indexed lookup can use the current value of another register to choose an element.

**Session**
A saved experiment with editable source, settings, captured audio and debugger state.

**Execution trace**
An ordered history of DSP instructions and the values observed during a run. It can cover several interacting **patches**.

**Trace window**
The interval of an **execution trace** still available for inspection and replay. A rolling window retains the most recent history within the chosen time and memory limits.

**Capture**
A copy of an interval of DSP execution for independent inspection and replay. Live processing continues during capture.

**DSP pause**
A stop at a common execution point for every running **patch**. The patches retain their state and audio output is silent until playback resumes.

**Trace branch**
An alternative continuation of an **execution trace** from a chosen point. The original run remains available for comparison.

**Wave**
A sound source or processor with a current sample and a lifecycle that includes advance, attack, release and stop.

**Advance**
An explicit step in a **wave**’s evolution. A **DSP program** can sample the same phase repeatedly before advancing it.

**Numeric profile**
The arithmetic format and precision chosen for a build of the DSP engine.

**Native operator**
A built-in audio operation available to a **DSP program**.

**Dry signal**
The input before the effect.

**Wet signal**
The processed sound before mixing with the **dry signal**.

## MIDI Signal Processing

**Signal port**
A named input or output for a particular kind of signal. A MIDI port can carry several notes at once.

**MIDI Signal Processing (MSP)**
Processing a performance as ordered MIDI messages. Examples include generating a chord, changing velocity and selecting an output **signal port**.

**MIDI filter**
A programmable part of the rig with its own input and output **signal ports**. Its program can emit messages from incoming events, its playing state or a **shared value**, even during an empty **processing window**. A note of identical pitch at its input and output represents two distinct events.
_Avoid_ using “filter” on its own when a sound processor such as a low-pass filter is also in the discussion.

**Passthrough**
A behaviour of a connected **MIDI filter** that emits a matching message for each incoming message. The filter still receives the performance.

**Processing window**
An interval of performance time whose ordered messages a **MIDI filter** can consider together before emitting its first result. Several messages can occur at the same instant. An empty window has no incoming MIDI messages.

**Shared value**
A current setting or measurement that a **MIDI filter** and a DSP patch deliberately share on one device. For example, the number of held keys can control how bright an instrument sounds.

**Gate**
The active interval between a note's attack and release. In a harmonizer, one input gate can control several independently emitted output notes, even when none shares the input pitch. An instrument may keep sounding after release.

**Ruleset**
A collection of rules that match incoming events or the current playing state and specify the actions to take. Several rules can respond to one event.
