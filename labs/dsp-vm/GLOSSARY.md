# DSP virtual machine

The DSP lab covers authoring, playing and inspecting programmable audio.

## Language

**DSP program**
A reusable set of audio instructions and entry points. It can implement a sound from arithmetic or combine **native operators** and **scripted operators**.

**Patch**
A playable arrangement of **native operators** and **scripted operators** with their parameters, connections and buffers.

**Register bank**
The numbered registers of one running **patch**. Two operators share a value when they use the same register.

**Scripted operator**
A **DSP program** used inside another **DSP program**.

**Channel**
One stream of samples within an audio input or output. A stereo signal has two channels.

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
A readable name for a numbered register. Two aliases for the same register refer to the same value.

**Indirect register**
A reference to a parameter or a region of a buffer. An indexed lookup can use the current value of another register to choose an element.

**Session**
A saved experiment with editable source, settings, captured audio and debugger state.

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
