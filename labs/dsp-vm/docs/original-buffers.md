# Local DSP buffers and audio outputs

Jill’s [miniMIDI design files at 0554c951](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref) separate local DSP storage from the buffers that move samples to and from hardware.

| What the design identifies | Evidence |
|---|---|
| A working buffer | Slides 13–14 of [DSP Buffers.pptx][dsp] specify input and output buffer numbers, offsets and a length for mixing and convolution. Mixing also takes scale factors. The drawing separates the DSP working area from I²S and USB I/O. |
| A position in time | Slides 12, 15 and 17–18 of [DSP Buffers.pptx][dsp] show alternating I/O buffers. The demultiplexer fills the last working input slot. The multiplexer takes the first working output slot. |
| A physical connection | Cells `H2:I11` and `H16:I25` on `Sheet2` of [MiniDSP buffers.xlsx][sheet] label I²S lines 1–16 and clock pins. Slides 1–2 of [mM_Audio.pptx][audio] show the codec serial interface and I²S input, output and clock connections. Neither file specifies a TDM slot assignment. |

## What the delay estimate covers

Slide 12 of [DSP Buffers.pptx][dsp] budgets four buffer periods for the I/O path. Both [workbook][sheet] examples use 0.25 ms per period (`C8`) and calculate 1 ms (`G6 = C8*4`). That period contains 12 samples per channel at 48 kHz on `8x8` or 24 at 96 kHz on `16x16` (`C4:C8`). Both sheets budget 64 small buffers of 2 ms each and separate longer buffers (`C9:C13`). These are design estimates.

## What ran in the original code

The [firmware configuration](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/hwConfig.h#L216-L243) names USB, synth, microphone, speaker and DSP tracks. At 48 kHz it sizes [one array](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.h#L14-L26) as 10 tracks × 8 time slots × 48 PCM16 samples. Each slot spans 1 ms. These periods describe transfers. The capacity of a working buffer is a separate quantity.

The [USB code](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp#L113-L145) chooses initial positions at offsets +2 and −1, then advances each position around the ring. It [deinterleaves input](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp#L335-L345) into two tracks and [interleaves output](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp#L273-L284) from two tracks. The device consumes track data regardless of which DSP instance supplied it.

The [interpreter](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp#L162-L166) can select a global buffer by number. [Wave lookup](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/wave_root.h#L10-L29) anticipates moving some entries as the current slot advances. Its page parameter is unused. The [I²S module](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_I2S_Audio.cpp#L18-L45) still has startup calls commented out.

## Interpolation in the two interpreters

The original [lookup declarations](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.h#L149-L168) and [handlers](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp#L990-L1152) use one coordinate. The ×2 layout stores each sample alongside its difference to the next sample. The current [INTERP](../src/vm.cpp#L513-L526) reads two neighbouring samples from one periodic table and wraps at the end.

Morphing between two waveforms takes a second coordinate. Read both at the same phase, blend by the morph position and advance the phase once. Neither interpreter defines a single opcode for that operation. The [target design](adr/0017-device-buffer-map.md) adds one. See the [fixed-point comparison](lookup-precision.md) for delta storage, the legacy fraction mask and generator credits.

## What the VM decides

Under [ADR 0010](adr/0010-single-core-patch-execution.md), a later patch can read an earlier patch’s write in the same cycle. The diagrams leave that ordering and the rules for multiple writers open. The [v2 TDM proposal](../../../docs/firmware-research/08-tdm-peer-transport.md#physical-bus-and-frame) assigns transmission rights by lane and slot within a frame. A local buffer number alone gives no board permission to transmit.

### Agreed target design

The [device buffer map](adr/0017-device-buffer-map.md) fixes physical capacity. A window selects the range a patch uses. The [track interface](adr/0018-device-local-audio-tracks.md) connects devices by frame time. At 48 kHz, the workbook’s 8×8 plan budgets 64 short buffers of 96 cells and six long buffers of 16,384 cells. Other board profiles can choose different counts and sizes.

| Stage | What becomes fixed |
|---|---|
| [Assemble](adr/0020-pack-registers-at-assembly.md) | Each program gets a compact register layout. Six voices can run the same instructions with six separate banks. |
| [Install from SD or USB](adr/0019-link-named-buffers-at-installation.md) | Resolve named buffers for this device, reuse identical immutable tables and store the linked patch in flash. A shared name such as `B12` can use different local slots in two programs. |
| Activate | Bind each VM’s numbered slots to storage from the fixed pools. Keep the linked code unchanged. |
| Play | An external delay receives a send and supplies a return. Its storage stays on the remote device. |

The current [rack loader](../src/package.cpp) still sizes shared storage from patch declarations, and the [VM](../src/vm.cpp) copies program tables into each voice. The target map, link-time placement and physical TDM handoff remain design work. The original [package notes](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md#L86-L124) sketch named references resolved before writing flash.

### Proposed boundary to test

Give each patch a stable numbered view with a length and access permissions. Keep persistent local buffers bound to their storage. Bind tracks to the appropriate time window before execution and publish completed outputs afterward. An indirect selection retained across blocks must follow its buffer number when the underlying window changes.

Test a local modulation buffer alongside a moving audio track. Read a single impulse after the ring wraps. Verify that two consumers see the same sample, the old window never leaks into the new one and the modulator retains its value across the boundary. Keep device clock synchronization and wire framing in the [audio buffering experiment](../../audio-buffers/BRIEF.md).

[dsp]: https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref/DSP%20Buffers.pptx
[sheet]: https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref/MiniDSP%20buffers.xlsx
[audio]: https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref/mM_Audio.pptx
