# Route audio tracks between devices on a frame timeline

Each microcontroller owns its buffer numbers. TDM configuration connects audio tracks across devices, so a program sees only local buffers and changing a remote buffer number does not require changing its DSP code. Audio frames define time independently of DSP block length, transport transfer size and buffer capacity.

## Consequences

- Two patches using the same shared cell on one device communicate in [execution order](0010-single-core-patch-execution.md). Matching names or numbers across devices create no connection. A route can connect an output linked to buffer 5 on one device to an input linked to buffer 37 on another.
- A rotating track’s time slot is an interval of audio. A TDM slot is a word position on a lane within one wire frame. The [transport](../../../../docs/firmware-research/08-tdm-peer-transport.md) owns the lane and slot assignments.
- With the bus clock running, the [frame timing](https://www.analog.com/media/en/technical-documentation/user-guides/adau186x-hardware-reference-manual-ug-2257.pdf#page=44) fixes each word’s position. A transmitter may present stale or unintended samples. The DSP consumes its track without interpreting the contents as a transport failure. Clock loss and local transfer overruns belong to the transport.
- One DSP block sees a continuous sequence of frames even when it crosses the physical end of a ring. The buffering layer handles the split. Block and postblock hooks each run once. This defines the visible sequence without prescribing a copy.
- Present a remote delay as an ordinary output track for the send and an ordinary input track for the return. A separate Processing board can own the delay history and stream it to its SD card. The local program sees the same track interface regardless of how the remote effect stores samples.

Device synchronization, buffering and transmission belong to the [audio buffering experiment](../../../audio-buffers/BRIEF.md). The remote board owns storage stalls. The transport experiment covers loss of synchronization and end-to-end timing.
