# Send MIDI with the audio for its time slot

A producer can write a MIDI track directly or use a [buffered send](0008-buffer-transmit-bursts.md) to fill successive slots. The transport takes each slot’s messages when it takes the corresponding audio. A single TDM send can feed multiple receivers. For example, B can play the notes while C uses them to control lights.

## Circular MIDI tracks

Use the [same four ring sizes](0002-preconfigure-track-windows.md#four-ring-sizes) and slot rotation as audio. Each slot contains 64 bytes of payload and a separate count of complete messages. With the [eight-byte local record](../../../dsp-vm/docs/midi.md#bounded-storage-and-failure) there is room for eight messages. An instrument can inspect the count and remaining room in the selected slot. Checking room leaves it available to other writers.

Past, present and future slots are writable. Relative slot offsets wrap. A MIDI delay can read a chord from history, transpose it and append it to the current slot. Editing a past slot alone sends nothing. When a slot is recycled into the far end of the future window, reset its message count to zero. Preserve the count and records when a prepared slot becomes current.

## A ten-note chord

An instrument can spread a burst over slots. Suppose slots 100 and 101 start empty and [slot 99 is on the wire](0011-keep-wire-slot-numbers.md#one-slot-in-flight).

| What the instrument does | Slot 100 | Slot 101 |
|---|---|---|
| During 99, append eight notes to `+1` | 8 used, 0 free | 0 used, 8 free |
| During 99, append two more to `+2` | 8 used, 0 free | 2 used, 6 free |
| During 100, inspect `+1` before adding anything | In flight | 2 used, 6 free |

Assuming no intervening edits, the last two notes travel ⅔ ms later. Their presence consumes two places in slot 101. If another writer adds a CC before the check, the instrument finds five places free. The count measures occupancy. Editing the local copy of slot 100 after the adapter has taken it cannot change the packed transmission.

On a direct send the instrument chooses whether and where to write ahead. A full slot keeps its existing messages. A failed append leaves the message out. With three future slots, `+4` wraps to the oldest history. An instrument looking for a later send must stop at `+3`. With a buffered send, the instrument can submit all ten messages and let the queue hold the final two until space is available.

The current [DSP-VM instructions](../../../dsp-vm/src/vm.cpp#L388-L396) report room and failed appends for one output list. The [VM clears that list](../../../dsp-vm/src/vm.cpp#L236-L240) at the start of each window. Access to a particular rotating track slot is a new interface to agree with DSP-VM.

## What goes across

One [time slot](0006-count-tdm-frames.md#what-one-slot-holds) spans ⅔ ms. A mono audio track supplies 32 samples. A MIDI track can supply zero messages, one Note On or a whole chord. Keep the order, including a release followed by a retrigger. The sending and receiving stages can take time even with clocks in sync.

One [configured MIDI channel on a lane](0009-advertise-lane-maps.md) represents one virtual MIDI cable. The cable can carry all 16 conventional MIDI channels. The lane and position identify the source. Listeners route the cable through their local Patchbay.

Each short MIDI message occupies four bytes on the wire. In order, these are message length, status, data 1 and data 2. Length counts the original MIDI bytes, including status. Keep [the original message](../../../dsp-vm/docs/adr/0026-preserve-short-midi-messages-for-programs.md) intact, including zero data bytes. Eight messages take 32 bytes of a 64-byte block. This leaves 32 bytes for the count, framing and spare capacity. Longer transfers need their own framing.

For example, if C, E and G occupy slot 100 and nothing occupies 101, the transport sends the chord with 100 and an empty MIDI interval with 101. If it misses 100, it moves on. It never fetches the chord from history to add it to 101. Messages still waiting in a transmit queue can fill later slots. A missed Note Off can leave a voice sounding. [Panic](0010-resume-the-rig.md#what-panic-clears) clears queued musical traffic and the entire live MIDI ring, including history. Resume admits fresh traffic.

This rule covers musical traffic. Device-specific commands and replies retain explicit addresses. Health messages and link recovery have separate delivery requirements.

## How precise the timing needs to be

Audio stays aligned by sample. The time slot supplies the timing for inter-board MIDI. Apply received messages in order as one batch. The link needs no sample timestamp per note. For [R02](../../../orchestration/rounds/PLAN.md), record the source slot and order alongside the observed arrival and first rendered sample. These measurements can show latency without asking B to schedule a future attack.

[DSP-VM](../../../dsp-vm/docs/adr/0028-use-the-device-buffer-map-for-midi.md#finish-the-list-before-handing-it-over) already hands over generated MIDI in list order and preserves offsets supplied on local timed inputs. Those local offsets remain useful. Port numbers, voice selection and other local metadata stay on their respective boards.

## Following a note through R02

Use the [same input and output positions](0012-position-processor-windows.md) for a received MIDI batch as for received audio. In the example both B and C prepare one slot ahead.

| Wire slot | Work on the stack |
|---|---|
| 100 | A transmits a Note On. B receives it in MIDI slot 100. |
| 101 | B applies the batch in order before rendering the first sample of audio slot 102. |
| 102 | B transmits 102. C and A receive the same dry sound. |
| 103 | C processes 102 into 104, including the echo tap. |
| 104 | C transmits 104. A receives the mix. |
| 105 | A can use 104 once unpacked. USB collects completed samples at its own pace. |

The starts of 100 and 104 are 128 frames or 2⅔ ms apart. This is a scheduling example. A voice can take time to become audible and the USB capture path adds its own delay. Measure the first actual sound separately.
