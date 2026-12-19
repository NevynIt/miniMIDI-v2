# Start each input and output window at sample zero

Give an instrument or effect [local windows](../../../dsp-vm/docs/adr/0017-device-buffer-map.md) positioned for the work it is doing. The board can schedule a different output slot without changing the program, the track sizes or the [slot numbers on the wire](0011-keep-wire-slot-numbers.md).

## What sample zero means

In the +1 example, while the stack carries 100, a filter reads completed input 99 and prepares 101. If a second local effect follows that filter in the same pass, it can read the filter’s result immediately. [Switchback uses +2](0013-use-two-slots-for-r02.md) for its measured default.

| Processor | Its input at index 0 | Its output at index 0 |
|---|---|---|
| Filter | First sample of received slot 99 | First sample of filtered slot 101 |
| Gain after the filter | First sample of filtered slot 101 | First sample of output slot 101 |

Both use indices 0 through 31. The second processor can read sample 11 as soon as the first has written it in [execution order](../../../dsp-vm/docs/adr/0010-single-core-patch-execution.md). The whole chain can share one output deadline. A running call keeps its window positions even if the clock advances.

A patch that wants the shared timeline can still address the [writable track ring](0004-writable-circular-tracks.md) explicitly. For example, an echo measures 12,000 samples back from its selected dry input to get a 250 ms repeat. Measuring from the output instead would change the echo interval when the board changed its schedule.

## How far ahead to write

Choose the output position locally when configuring the work. For a live input, the time from the end of 99 to the start of the selected output differs from the delay between corresponding samples.

| Wire slot | Completed input | Output | Time available before output starts, at most | Delay between corresponding samples |
|---|---|---|---:|---:|
| 100 | 99 | 101 (+1) | ⅔ ms | 64 frames · 1⅓ ms |
| 100 | 99 | 102 (+2) | 1⅓ ms | 96 frames · 2 ms |
| 100 | 99 | 103 (+3) | 2 ms | 128 frames · 2⅔ ms |

Allow for [unpacking, packing and DMA](0011-keep-wire-slot-numbers.md#what-has-to-fit) within that time. A longer lead can absorb occasional long computations. Every ⅔ ms another block of 32 frames arrives. The board must keep up over time and the longest bursts must fit the available lead. The transport still has work due every slot.

With [three future slots](0002-preconfigure-track-windows.md#four-ring-sizes), 103 is the last future slot available during 100. A processor preparing 103 has used all three. Advancing its local window cannot create more future storage.
