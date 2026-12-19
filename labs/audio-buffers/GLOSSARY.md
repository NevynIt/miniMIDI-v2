# Audio Buffers

These terms describe how audio travels through a miniMIDI stack. See [DSP-VM](../dsp-vm/GLOSSARY.md) for what a program sees and [Performance](../orchestration/GLOSSARY.md) for musical time.

## Language

**Board profile**

The memory, clocks and connections a particular miniMIDI board design supports. A profile can include a microSD socket even when the board has no card installed.

**Audio frame**

One sample instant across all audio channels. A stereo pair contributes two samples to one frame.

**Frame number**

The position of an **audio frame** on the stack’s shared timeline. The number keeps advancing as a **track ring** wraps or a musical phrase repeats.

**Time slot number**

The position of a **time slot** on the shared timeline. Slots 100 and 108 occupy the same position in an eight-slot **track ring** but describe different times.

**Current slot**

The **time slot** in progress on the shared audio clock. While the stack transmits slot 100, every board calls it 100.

**Blind spot**

The **current slot** on a live **TDM send** or **TDM receive**. Incoming samples may still be arriving and outgoing samples may already have left the track.

**Audio track**

A stream of samples available to a program through a local buffer. A track can carry sound from another board.

**MIDI track**

A stream of [MIDI buffers](../dsp-vm/GLOSSARY.md#midi-signal-processing) on the same timeline as the **audio tracks**. Each **time slot** can hold an ordered list of messages, including an empty list.
_Avoid_ confusing this stream with a sequencer track that stores a musical part.

**Shared track**

One local **audio track** or **MIDI track** used by several processors. A reader sees the contents at the time it reads them.

**MIDI message count**

The number of complete messages present in one **time slot** of a **MIDI track**. The remaining room is the slot’s capacity minus its count.

**Direct send**

A producer writes into a chosen **time slot** itself. The producer decides how to handle a full slot.

**Buffered send**

A producer gives messages to a **transmit queue**. The transport fills successive **time slots** from that queue as space becomes available.

**Transmit queue**

The ordered messages waiting for space on one buffered output. All listeners of the same transmission hear the same sequence.

**Buffered merge**

A **buffered send** that takes the ordered messages from several sources for one output.

**Buffer window**

The range of cells a program can address through a local buffer number. Index zero is the first cell of that window, which can be a different point in time for each input and output.

**Output slot**

The **time slot** a processor is preparing on an output **track ring**. Two processors running together can prepare different output slots.

**Time slot**

A group of 32 consecutive **audio frames**, lasting two thirds of a millisecond at 48 kHz. All **audio tracks** and **MIDI tracks** in a stack use the same interval. One [processing tick](../orchestration/GLOSSARY.md) normally spans one time slot.
_Avoid_ confusing a track’s time slot with a **TDM slot** on the wire.

**Track size**

The number of **time slots** a **track ring** holds, including past, present and future. On an **audio track** each slot holds 32 samples per channel.

**Track ring**

The circular sequence of **time slots** holding one **audio track** or **MIDI track**. An **audio track** is continuous across slot boundaries. Offsets a full turn apart refer to the same position.

**Track window**

The span of time that a **track ring** currently represents. It includes retained history, the current **time slot** and space for future samples.

**Track history**

The past portion of a **track window**. A processor can change what another processor will read from that history.

**Future slots**

The **time slots** ahead of the current one in a **track window**. They can already contain sound or MIDI messages prepared for later playback.

**Path latency**

The time between corresponding **audio frames** entering and leaving a signal path. Several processors can finish at different times and still deliver their results in the same **output slot**.

**Latency compensation**

Alignment of parallel paths at a mix by accounting for differences in **path latency**. An intentional echo retains its delay.

**TDM lane**

One data line on the inter-board audio bus. The lanes share the bit clock and frame sync.

**TDM frame**

One complete round of word positions across the **TDM lanes**.

**TDM slot**

One word position on one **TDM lane** within a **TDM frame**.
_Avoid_ calling this a **time slot** when discussing track storage.

**TDM channel**

A recurring 16-bit position in each **TDM frame**, configured to carry audio, MIDI or other inter-board data. A 32-bit **TDM slot** contains two such positions.

**Bus manager**

The board responsible for coordinating discovery and assigning resources across the stack. A takes this role in the three-board phrase.

**Channel map**

The assignment of the **TDM channels** on one **TDM lane**. The writer advertises the signal type and local port for each position after the **system channel**, including which positions are unused.

**System channel**

Channel 0 of each active **TDM lane**. Its writer uses it for essential communication between boards, including Panic, the **channel map**, device settings and link status.

**System block**

The 64 bytes sent on one **system channel** during a **time slot**. The block spans 32 **TDM frames**.

**System flags**

The first byte of every **system block**, including when there is no queued message. One bit carries the writer’s **Panic request**.

**Panic request**

A board’s own request for the rig to enter Panic. Other boards respond without repeating it as their own request.

**Panic**

The [rig state](../orchestration/docs/adr/0002-stop-at-handoff.md#panic-stays-engaged-until-resume) that suspends musical output until the player explicitly chooses Resume. A board can be in Panic while its own **Panic request** is clear.

**Resume**

The player’s action to end **Panic** across the stack. A newer or simultaneous **Panic request** keeps musical output suspended.

**TDM send**

A [Patchbay sink](../orchestration/GLOSSARY.md#patching-a-rig) on the transmitting board. A signal patched here goes onto the assigned inter-board channel.

**TDM receive**

A [Patchbay source](../orchestration/GLOSSARY.md#patching-a-rig) on a listening board. Several boards can receive the same transmission.
