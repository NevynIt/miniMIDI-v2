# Allow MIDI filters and DSP patches to share local values

On one device, a MIDI filter and a DSP patch can deliberately share a value through a buffer. For example, a filter can count held keys and an instrument can brighten a sustained note as that count rises. Authors can use the value directly without sending a controller message for each change.

## Consequences

Reading the current value cannot recover every change between reads. To capture changes in a MIDI take, emit messages and route them to the [recording port](0001-record-the-routed-input.md). A shared write alone creates no MIDI traffic.

On one core, use [execution order](../../../dsp-vm/docs/adr/0010-single-core-patch-execution.md). If MSP writes 3 and DSP reads that cell next, DSP sees 3. If another writer intervenes, DSP sees the later value. A note carries no automatic snapshot of the buffer. Adding a wait to align a note with a particular value would spend Pico time and change what authors can do with ordering.

Make core placement and order visible to authors. The [DSP buffer decisions](../../../dsp-vm/docs/adr/0019-link-named-buffers-at-installation.md) describe sharing on one device. Communication between cores needs its own explicit handoff. This decision adds no cross-core timing guarantee.
