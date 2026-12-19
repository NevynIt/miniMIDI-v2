# Offer a bounded queue before fixed transmission slots

A sequencer can produce a chord, releases and controller changes at the same instant, then leave many slots empty. Enable buffered sends by default for sequencer outputs and MIDI merges. Other producers can choose a buffered send or the [direct write path](0007-send-midi-in-time-slots.md#a-ten-note-chord). Audio Buffers accepts messages as they arrive, fills available space in the outgoing slot and holds the rest for later slots.

The same service can feed [other message channels](0006-count-tdm-frames.md#configuring-a-tdm-channel). Each channel’s encoder handles its own record format and framing. Audio continues on its sample clock. A short burst trades a little timing spread for fewer lost messages. Sustained excess traffic can still fill the queue and cause loss.

## Where to put the queue

Put the queue before the first limit that would discard messages. Give each buffered output its own queue. One TDM send uses a single queue however many boards listen. Avoid automatically adding another queue at every stage along a path. Placement determines which listeners experience the delay.

| Placement | What enters the queue | What the player hears |
|---|---|---|
| At a producer | The [sequencer’s output callback](../../../sequencer/src/player.cpp#L42-L44) can submit each event as it becomes due. | All listeners downstream of that buffered output hear the same spread. |
| At a merge feeding one send | Patchbay supplies events from the selected inputs in merge order. The service accepts them while the merge happens. | The busy send can take more ticks. A separate local branch can keep its own timing. |

The [Patchbay prototype](../../../patchbay/include/patchbay/engine.hpp#L17-L18) currently limits a block to 32 events. [Pushing into a full block](../../../patchbay/src/engine.cpp#L41-L54) loses the excess. Placing a queue after a truncated block cannot recover event 33. The same applies to the ninth event written directly into a full MIDI slot.

## Queue behaviour

Start each buffered MIDI output with room for **64 complete short messages**. At [eight bytes per local record](../../../dsp-vm/docs/midi.md#bounded-storage-and-failure), this costs 512 bytes of payload plus bookkeeping. The outgoing MIDI slot still holds eight records. Other message types can use the same service with their own record sizes.

Send the oldest waiting messages first. Take available space immediately, even if a single message is waiting. The Patchbay supplies merge order. The queue preserves that order, including a release followed by a retrigger.

If the queue is full, reject the newly arriving message in full, increment that output’s drop counter and report failure to the producer. Keep all previously accepted messages in order. This can lose a Note Off. [Panic and other essential system communication](0006-count-tdm-frames.md#essential-system-traffic) have reserved capacity.

## How much time a burst takes

The [sequencer desktop benchmark](../../../sequencer/docs/interface.md#capacity-and-evidence) recorded peaks of 9 simultaneous events in *After Hours* and 56 across eight tracks in the dense score. A [separate test](../../../sequencer/tests/check.cpp#L378-L383) puts [48 requests](../../../sequencer/include/mini/sequencer.hpp#L10-L11) for CC74 on one track at the same frame.

Suppose all events in a burst go to one idle MIDI send with room for eight per slot. The table measures the gap from the start of the first batch to the start of the last. It excludes time waiting for the first available slot, physical transmission and rendering.

| Events | Slots used | First to last batch |
|---:|---:|---:|
| 8 | 1 | 0 ms |
| 9 | 2 | ⅔ ms |
| 24 | 3 | 1⅓ ms |
| 48 | 6 | 3⅓ ms |
| 56 | 7 | 4 ms |
| 64 | 8 | 4⅔ ms |

While the [current slot is in flight](0011-keep-wire-slot-numbers.md#one-slot-in-flight), three empty future slots together hold 24 records. The queue can retain a longer burst without wrapping into track history. For example, with 64 messages waiting and eight places free in the next outgoing slot, the first eight go there and 56 remain queued.

## What survives a slot boundary

Messages waiting in the queue have yet to enter a transmit slot. They can still be sent. Once placed in a slot, they follow the existing [missed-slot rule](0007-send-midi-in-time-slots.md#what-goes-across). Never replay a missed slot from history.

Apply the current [Patchbay wiring](../../../patchbay/docs/adr/0002-separate-patching-from-processing.md) when routing a prepared source slot. An event already routed into a particular send stays with that send. [Panic](../../../orchestration/docs/adr/0002-stop-at-handoff.md#panic-stays-engaged-until-resume) clears waiting musical traffic and prepared future MIDI. Control traffic remains available. Resume starts with fresh music.
