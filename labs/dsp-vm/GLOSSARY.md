# DSP virtual machine

The DSP-VM lab covers authoring, playing and inspecting audio, [MIDI](#midi-signal-processing) and mixed programs.

## Language

**DSP program**
A reusable set of instructions and entry points for audio, **MIDI Signal Processing** or both. It can also act on a **shared value**.

**Mixed program**
A **DSP program** that works with both audio and MIDI. For example, a singer’s loudness can shape the sound and trigger bass notes in the same program.

**Patch**
A playable arrangement of **native operators** and **scripted operators** with their parameters, connections and buffers.

**Patch instance**
One running copy of a **patch** with its own **register bank**, parameters and private state.

**Complex patch**
A group of **patch instances** that run as a single **patch**. Its compiled package is self-contained. Its instances communicate through **shared buffers** and run in declaration order within each phase.

**Instrument**
A playable sound that gives musical meaning to its inputs. An instrument can respond to a whole chord together, assign notes to **voices** or combine both approaches.

**Voice**
One place in an **instrument** for a note and its release tail. Each voice has its own **patch instance**, which can itself contain several parts.

**Polyphony**
The maximum number of simultaneous **voices** in one **instrument**.

**Voice allocation**
The assignment of notes to **voices**, including the choice of what happens when every voice is occupied.

**Voice allocator**
An optional part of an **instrument** that manages **voice allocation**. A six-voice pad can use one allocator for the notes chosen by a harmonizer.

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

**Audio channel**
One stream of samples. A program can process a stereo pair together and expose left and right on separate **signal ports**.

**Audio frame**
One sample instant across all **audio channels**. A stereo frame contains a left sample and a right sample.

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
The version of a **DSP program** currently running. It can keep playing while the **draft** changes.

**Autonomous program**
A **DSP program** that can produce signals or change state without incoming signals. A modulator can keep advancing and writing a **shared value** with no public **signal ports**.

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

**Musical breakpoint**
A debugger stop triggered by a musical event or condition, such as a note on a chosen output, a controller crossing a threshold or a **voice** assignment.

**Trace window**
The interval of an **execution trace** still available for inspection and replay. A rolling window retains the most recent history within the chosen time and memory limits.

**Capture**
A copy of an interval of DSP execution for independent inspection and replay. Live processing continues during capture.

**DSP pause**
A stop at a common execution point for every running **patch**. The patches retain their state and audio output is silent until playback resumes.

**Live step**
Forward execution from a **DSP pause**. An action performed during a live step can affect connected equipment.

**Trace replay**
Reconstruction of a recorded run from its captured state and inputs. It lets the author revisit earlier instructions and inspect the resulting actions.

**Transport Stop**
A musical signal that playback has stopped. A **patch** can continue producing sound or modulation through a transport Stop.
_Avoid_ confusing this with a **DSP pause**.

**Trace branch**
An alternative continuation of an **execution trace** from a chosen point. The original run remains available for comparison.

**Wave**
A sound source or processor with a current sample and a lifecycle that includes advance, attack, release and stop.

**Advance**
An explicit step in a **wave**’s evolution. A **DSP program** can sample the same phase repeatedly before advancing it.

**Numeric profile**
The arithmetic format and precision chosen for a build of the DSP engine.

**Native operator**
A compiled operation available to a **DSP program**. It can process a signal or perform an action.

**Dry signal**
The input before the effect.

**Wet signal**
The processed sound before mixing with the **dry signal**.

## MIDI Signal Processing

**Signal port**
A named input or output for a particular kind of signal. Each public audio port carries one **audio channel**. A MIDI port can carry several **MIDI channels**.

**MIDI merge**
The combination of messages from several sources into one ordered input. The receiving **DSP program** sees the resulting **signal port** and messages. Two identical messages still count as two events.

**Short MIDI message**
A complete MIDI 1.0 message of one to three bytes, such as a timing clock, a program change or a note attack.

**MIDI record**
One occurrence of a MIDI message with its local **signal port** in a **processing window**. A record can carry a more precise time. Its place in the sequence distinguishes events at the same instant.

**Working message**
A MIDI message an author can create or change while preparing a performance. A harmonizer can change its pitch three times and leave three distinct **MIDI records** in the output.

**MIDI buffer**
A bounded sequence of **MIDI records** for a **processing window**. Its count is the number of records present. Its capacity is the number that can fit.

**MIDI output handoff**
The point at which the program finishes preparing its outgoing **MIDI records** and makes the result available to the next stage. A receiving instrument may sound the notes later.

**Local output**
A **signal port** chosen by a program for an outgoing signal. Bass and Lights can be separate local outputs even when their messages share a **MIDI buffer**.

**MIDI channel**
One of the sixteen numbered destinations for channel messages within a MIDI 1.0 stream. Two **signal ports** can each carry notes on channel 1.

**MIDI Signal Processing (MSP)**
Processing a performance as ordered MIDI messages. Examples include generating a chord, changing velocity and selecting an output **signal port**.

**MIDI filter**
A programmable part of the rig with its own input and output **signal ports**. Its program can emit messages from incoming events, its playing state or a **shared value**, even during an empty **processing window**. A note of identical pitch at its input and output represents two distinct events.
_Avoid_ using “filter” on its own when a sound processor such as a low-pass filter is also in the discussion.

**Passthrough**
A behaviour of a connected **MIDI filter** that emits a matching message for each incoming message. The filter still receives the performance.

**Processing window**
An interval of performance time whose ordered MIDI messages a **DSP program** can consider together before emitting its first result. An empty MIDI window spans time even when it contains no incoming messages.

**Shared value**
A current setting or measurement that a **MIDI filter** and a DSP patch deliberately share on one device. For example, the number of held keys can control how bright an instrument sounds.

**Gate**
The active interval between a note's attack and release. In a harmonizer, one input gate can control several independently emitted output notes, even when none shares the input pitch. An instrument may keep sounding after release.

**Ruleset**
A collection of rules that match incoming events or the current playing state and specify the actions to take. Several rules can respond to one event.
