# Configure track history and future space before playback

Define four standard track sizes across [both Pico families](0001-support-both-picos.md). Each holds a power of two samples per channel. An instrument requests an exact size. Check that the board can supply it when loading the instrument. If it cannot, fail the load and identify the missing resource. Silent resizing would change which sounds a [wrapped tap](0004-writable-circular-tracks.md) can hear.

The board profile determines how many rings it can supply. There are no custom lengths, per-track adjustments or negotiations with readers. This fits DSP-VM’s [named requirements and checks at installation and activation](../../../dsp-vm/docs/adr/0019-link-named-buffers-at-installation.md).

## One format across the stack

All boards use signed 16-bit PCM at 48 kHz on audio tracks and between boards. Each time slot holds 32 audio frames, or 64 bytes per mono track. That gives 1,500 slots per second. [MIDI tracks](0007-send-midi-in-time-slots.md#circular-midi-tracks) use the same interval and payload capacity with a separate message count per slot. Wider arithmetic inside an effect and the way the link packs samples into TDM words are separate choices.

## Four ring sizes

The four sizes use 8, 10, 12 and 14 address bits. Each step quadruples the sample count. This lets a small ring serve a live input and a large one hold a musical echo. One mono ring of each size costs 42.5 KiB in samples.

All sizes have the same number of future slots. After reserving those and the current slot, every remaining sample belongs to history. The last two columns use the **working layout of three future slots** from Q19, or 96 frames of space ahead.

| Size | Audio sample address bits | Samples per channel | Total slots | Payload per track | Past slots | History |
|---|---:|---:|---:|---:|---:|---:|
| 0 | 8 | 256 | 8 | 512 B | 4 | 2.67 ms |
| 1 | 10 | 1,024 | 32 | 2 KiB | 28 | 18.67 ms |
| 2 | 12 | 4,096 | 128 | 8 KiB | 124 | 82.67 ms |
| 3 | 14 | 16,384 | 512 | 32 KiB | 508 | 338.67 ms |

At 120 BPM an eighth note lasts 250 ms, exactly 12,000 samples or 375 slots. A size 3 track can supply that tap on board C. On size 0 the same relative read wraps to `+1`. It can pick up something another processor has prepared for the next slot.

## Advancing the window

For a ring of `N` samples, `S` frames per slot and `F` future slots, history holds `N − (F + 1) × S` samples per channel. A relative sample offset wraps at `N` regardless of the split. The split determines which samples get cleared on the next advance.

On a one-slot advance, [Audio Buffers](0006-count-tdm-frames.md) takes the first frame of the **new** current slot, adds `F × S` and clears the next `S` samples, starting there. Every track recycles the same interval on the audio timeline. Only the address mask `N − 1` varies by size.

Processors can share [writable history](0004-writable-circular-tracks.md) and prepare future audio. Each processing call keeps a stable reference for the current slot, even if the hardware clock advances during the call.

Use the [local numbered buffers](../../../dsp-vm/docs/adr/0017-device-buffer-map.md) for the cells a program can access. The same interface can expose a prepared portion of an SD recording. Space for a future interval says where it can be written. A live microphone can only supply samples it has captured.

## Example

With four past slots, one current slot and three future slots, a writer working at interval 100 can put a click in interval 103. After one advance the click is two slots ahead. After three advances it is current. Advancing alone must preserve the click. Both readers of that track can hear it at the same sample.

This is the size 0 ring with three future slots. A [DSP block crossing a ring wrap](../../../dsp-vm/docs/adr/0018-device-local-audio-tracks.md) still runs its block and postblock phases once each.

## What the original code counted

The [wave generator](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/types.h#L10-L19) used ten address bits for 1,024 samples and [indexed the waveform with the high bits of phase](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/wave_logic_builtin.h#L136-L149). The [audio tracks](../../../dsp-vm/docs/original-buffers.md#what-ran-in-the-original-code) used eight slots of 48 samples, or 384 samples per channel. The power of two applied to the slot count there.

The original 1 ms slot spans 48 frames. That would split some slots across the end of a power-of-two ring. Choosing 32 frames keeps every slot whole and lets both sample and slot offsets wrap with a mask. The [USB interface](../../../usb-descriptors/docs/design.md#timing) can still service packets at a 1 ms cadence.
