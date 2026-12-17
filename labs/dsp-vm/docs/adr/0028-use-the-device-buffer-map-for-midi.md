# Allocate MIDI and audio from the same fixed buffers

Use the [device buffer map](0017-device-buffer-map.md) for MIDI records as well as audio, controls, tables and delay lines. A program can reserve suitable storage from the same pools at activation. This avoids a separate MIDI allocator and keeps allocation off the playback path. Fixed capacities can leave unused space inside a buffer.

An audio window spans frames. A MIDI window contains a count of complete ordered records, possibly zero. The same amount of storage can hold different numbers of samples and records. Preserve the [message bytes](0026-preserve-short-midi-messages-for-programs.md) exactly in every numeric profile.

## What a program can access

- Allow both convenient MIDI operations and direct access to the underlying words within the declared bounds. Audio gain, normalization and clipping never apply implicitly to MIDI.
- Ordinary signal inputs are read-only. A transposer and a recorder can read the same input without changing what the other receives. The compiler may reuse storage once the original is no longer observable. Authors can still arrange deliberate interference through [explicitly writable shared buffers](0017-device-buffer-map.md).
- Start with one MIDI output buffer per program instance. Each record identifies its local output port. Notes for Bass and CCs for Lights occupy the same ordered list and compete for the same space. The Patchbay connects those ports to other programs or devices.

## Finish the list before handing it over

[`emit`](../../SCOPE.md#writing-midi-in-assembly) appends a copy of the working message to the output buffer. Reusing the working message for F♯4 leaves an earlier D4 intact. The program can still edit the output record itself until it hands off the completed list for the window. If it overwrites D4 in that list with E4, the next stage receives only E4 in its place. Sending at the first write would make the performance depend on temporary values. This boundary concerns buffered MIDI. It leaves [local shared writes](0023-share-local-values-with-dsp.md) immediately visible in execution order.

The [processing window](0022-expose-the-whole-window.md) gives generated messages their musical time. A downstream synth applies the completed batch in buffer order before rendering its first sample of the tick. This keeps both events in a release and retrigger without requiring automatic frame stamps or a chronological sort on the Pico. Existing timed inputs retain their [original offsets](0026-preserve-short-midi-messages-for-programs.md).

An attack and release can both run before a single sample sounds. A patch such as [Vocal Bass](../../SCOPE.md#play-the-bass-with-your-voice) can hold a gate across ticks to make a brief trigger audible. The VM imposes no minimum gate duration.

## When a MIDI output is full

Keep the messages already written. Drop each further message that cannot fit, including a release. Let the program check available capacity and detect a failed append. Never write a partial record, displace another event or automatically retry next time. A lost release can leave a note sounding. The author can check for room for a whole chord before starting it.

Measure record layouts, memory use, unused space and bursts in the [buffer comparison](../../SCOPE.md#one-buffer-inventory). Compare separate output buffers as a measurement baseline. The record encoding remains open.

## Invalid records and failed programs

A program can edit the underlying words. At handoff, skip an invalid record such as one addressed to a nonexistent port. Preserve the order of the valid records on either side. Keep the checks bounded and show the rejected record in Studio.

A [fatal VM fault](0013-live-fault-recovery.md) before handoff leaves the entire list unfinished. Discard that instance's pending MIDI output for the window and disable the instance. Previously handed-off messages and shared writes stand. Other instances keep running.
