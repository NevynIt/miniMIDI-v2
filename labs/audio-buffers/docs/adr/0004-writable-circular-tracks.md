# Let processors play with the whole track ring

A processor can read and write the past, present and future of a shared audio track. Relative slot and sample offsets wrap within that track. A player can deliberately move a tap through the end of the ring or rewrite the history another effect uses for feedback.

## What another processor hears

The microphone feeds one track. If the recorder reads it before a glitch processor rewrites a sample, the recording keeps the original. If the recorder reads that position after the edit, it records the change. Branching the signal gives neither reader a private copy.

An ordinary write replaces the sample. Addition is explicit. If a click is waiting three slots ahead and a synth writes a sine wave over it, the click disappears. Adding the sine wave preserves the click in the mix.

Suppose a delay reads a guitar hit from two slots ago. A second processor reverses the polarity of that hit in the track history. A third processor reading the same tap hears the inverted hit. The first read stands. Swapping the order of the processors changes the result, as in [DSP-VM’s local execution order](../../../dsp-vm/docs/adr/0010-single-core-patch-execution.md).

## What survives a turn

Take the [eight-slot example](0002-preconfigure-track-windows.md#example) with offsets −4 through +3. Each row describes a separate write with no intervening edits.

| Write at offset | Same location in this window | Result |
|---|---|---|
| −5 | +3 | The sound becomes current three advances later. |
| +4 | −4 | A reader can hear the change now. The next advance clears this oldest slot for reuse. |
| +8 | 0 | A later reader of the current slot gets the new sound immediately. |

Clear only the newly recycled samples as they enter the far end of the future window. Clearing each slot as it becomes current would erase sounds prepared ahead of time. The [existing rack](../../../dsp-vm/src/rack.cpp#L283-L285) clears its own streaming buffers at the start of a block. That behaviour needs to stay separate from track rotation.

## Scope

The [original slot calculation](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.h#L14-L26) already wraps relative slot numbers. Keep the circular behaviour local to the selected track. A full turn cannot reach another track, change an immutable table or edit the original sound library. The [DSP buffer map](../../../dsp-vm/docs/adr/0017-device-buffer-map.md) distinguishes circular operations from ordinary indexed access.

DSP-VM currently distinguishes [ordinary signal inputs from explicitly shared buffers](../../../dsp-vm/docs/adr/0028-use-the-device-buffer-map-for-midi.md#what-a-program-can-access). A processor editing the microphone track needs access to the writable ring. A reader can observe those edits even through a read-only view. The interface between Patchbay and DSP-VM needs to make that shared track available.

USB and TDM [read independently](0005-cooperative-playback.md). An edit can affect samples still waiting to be read. Each physical transmission still follows its assigned lane, epoch and deadline. A stale transmission remains a link fault even if its memory position happens to match a new one.
