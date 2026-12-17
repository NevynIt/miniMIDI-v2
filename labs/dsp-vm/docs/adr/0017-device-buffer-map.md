# Fix buffer capacity on the device and give patches windows

Each firmware profile defines the device’s numbered buffers, capacities and memory locations at build time. Installation checks each patch’s requirements against that inventory. This keeps memory use predictable on a Pico while allowing the same DSP instructions to address audio, controls, delays, waveforms and precomputed functions.

## Consequences

- A patch can use a whole buffer by default or specify an offset and a length in cells. A window must fit inside the buffer. Instructions count from zero within it. Physical cells 2,048 through 11,647 appear to the program as indices 0 through 9,599. A 9,600-cell delay at 48 kHz still lasts 200 ms inside a 16,384-cell allocation.
- Permissions, lifetime and sharing describe different properties. Voices can share one immutable waveform and one writable modulation signal while retaining private register banks and separate delay histories. Sharing an immutable table should cost one copy.
- Each program declares read, write or read/write access. Check known violations at assembly and compatibility with the chosen storage at installation. Several declared writers may target the same writable cells in [execution order](0010-single-core-patch-execution.md). Reject writes to immutable tables. Keep bounds and access checks for indirect targets that can only be known at runtime.
- Make circular addressing explicit in the operation. Ordinary indexed reads and writes stay bounded. A phase lookup into a periodic waveform can interpolate across its last and first samples. The guide must identify the edge behaviour of each operation.
- Generate immutable lookup tables during the build or package assembly. Allow Python generators and compile-time C++ definitions for waveforms, mathematical functions, custom values and banks. Resolve ordinary samples or stored sample/delta pairs to their corresponding lookup instructions at assembly. A stored delta must fit its representation. Changing a source sample invalidates adjacent precomputed deltas.
- A bank can reference equal-length windows in flash, SRAM, PSRAM and live audio tracks. The waves need no common physical allocation. A wavetable morph instruction reads two adjacent waves at one phase and interpolates between them. Phase wraps within each waveform. The morph coordinate stops at the first and last waves of the bank. Both inputs can be modulated. Sampling leaves phase advancement to the caller. See the [fixed-point comparison](../lookup-precision.md).
- Placement follows access needs. Keep private registers in SRAM. Flash can supply immutable data. Writable storage uses SRAM or available PSRAM, with PSRAM preferred for long delay lines.
- The [installer](0019-link-named-buffers-at-installation.md) matches named requirements to that inventory. A name such as `B12` leaves the physical number open.

The [original buffer designs](../original-buffers.md) budget several fixed sizes and specify processing ranges separately.
