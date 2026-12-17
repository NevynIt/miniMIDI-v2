# Design notes

## One source of USB descriptors

The portable [profile generator](../src/profile.cpp) builds the device descriptor, configuration, string table and firmware constants. Both the native command and WebAssembly link it. TinyUSB receives the exported bytes directly. Linux provides an independent copy through sysfs.

The starting point is Jill’s [miniMIDI generator](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/uti/usb_descr) and [USB modules and generated headers](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src). The C++ port preserves audio-first ordering, composite function layout, interface numbers, the original editable MIDI labels, paired embedded/external jacks, board serial identity and the time-indexed buffer concept. The generated MSC OUT constant in the snapshot was 7 while its endpoint byte was 6. The new port uses the same constant in both places and tests this mismatch.

The port count comes from the ordered list of labels. Every MIDI port adds four jacks and one association in each direction on bulk endpoint 5. Each extra port adds 32 bytes to the configuration descriptor. The MSC label moves with the list. All counts share the same endpoints and USB DPRAM reservation. Earlier JSON profiles default to four labels.

The original callbacks copied fixed stereo blocks regardless of the receive count. They also exposed gain and mute controls without applying them to samples. The lab accepts actual packet lengths, fixes the clock at 48 kHz, omits mixer controls, and uses no Lua or card driver. The original MIDI module had empty service functions. The new adapter echoes four-byte USB-MIDI packets without rewriting their cable numbers.

## Timing

The [device clock](adr/0001-pico-audio-clock.md) advances on the Pico timer. [Core 1](adr/0002-audio-core.md) schedules consecutive periods of 1333, 1333 and 1334 µs. A 64-frame block is due every 1⅓ ms. Core 0 handles USB transactions, including the 1 ms audio cadence. Two 1024-frame queues separate the timelines. Each queue has one writer, one reader and monotonic frame counters.

- The capture packetizer tracks the difference between elapsed Pico time and samples sent. It sends 47, 48 or 49 frames, allowing a small phase tolerance to absorb callback jitter.
- Playback compares samples received with elapsed time and feeds back a proportional correction in 16.16 frames/ms over the explicit IN endpoint. One frame of error contributes a correction of about 1/256 frame per ms. Corrections are bounded at ±0.5. See [USB Audio 2.0, sections 4.9–4.10](https://usb.org/sites/default/files/Audio2_with_Errata_and_ECN_through_Sep_14_2026.pdf#page=87).
- Queue depth controls initial fill in each direction. The block size, USB phase and host scheduling also affect observed delay. Capture waits for the first poll before starting its producer. Queue starvation yields silence and re-priming. Stopping a stream may leave a final empty or full queue while the host selects alternate setting zero. The test stores both in-stream and post-stop counters.
- In the pinned TinyUSB stack, restarting an isochronous transfer could encounter the previous buffer still marked available. SWD showed a panic in `_hw_endpoint_buffer_control_update32`. The RP2040 adapter disables the appropriate endpoint direction and clears its buffer control on alternate close. Recheck this workaround if updating the SDK.

## Full-speed resource model

| Channels each way | Bytes/ms each way | Maximum packet | Periodic estimate | USB DPRAM |
|---|---:|---:|---:|---:|
| 2 | 192 | 196 B | 349.803 µs | 1,792 B |
| 4 | 384 | 392 B | 655.393 µs | 2,176 B |
| 6 | 576 | 588 B | 961.149 µs | 2,560 B |

At 48 kHz PCM16, the peak packet carries 49 frames. The model sums both peak data transactions, a four-byte feedback transaction and the eight-byte CDC notification in a poll frame. It follows the Linux [full-speed bus-time calculation](https://github.com/torvalds/linux/blob/v6.12/drivers/usb/core/hcd.c#L1012-L1019) and [bit-stuffing and host delay constants](https://github.com/torvalds/linux/blob/v6.12/include/linux/usb/hcd.h#L587-L597). The [periodic reservation limit](https://www.kernel.org/doc/html/v6.17/driver-api/usb/usb.html) is 90% of a 1 ms full-speed frame. MIDI, CDC data and MSC use bulk transfers and compete for remaining bus time. Actual controller scheduling and other devices vary.

The **first constraint on 6×6 is bus time**. The two peak payloads alone are 1,176 bytes. With worst-case bit stuffing, they need about 915 µs at 12 Mbit/s before transaction overhead or feedback. Reducing the number of MIDI cables would leave this unchanged. The model blocks 6×6 export. No 6×6 hardware success is claimed.

All three profiles use the same ten non-control endpoint directions across numbers 1 through 6. Endpoint zero is reserved. The [pinned TinyUSB RP2040 driver](https://github.com/hathach/tinyusb/blob/86ad6e56c1700e85f1c5678607a762cfe3aa2f47/src/portable/raspberrypi/rp2040/dcd_rp2040.c#L68-L82) rounds buffers to 64 bytes and doubles bulk allocations. Starting at the [SDK DPRAM data offset](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2040/hardware_structs/include/hardware/structs/usb_dpram.h) of 384 bytes, add two rounded audio buffers, 64 bytes each for feedback and notification, and six 128-byte bulk buffers. The limit is 4,096 bytes. Application queues live in ordinary SRAM.

## Measurement boundaries

The host sends a deterministic per-frame pattern with distinct channel words. Capture finds the first matching frame, counts any preceding nonzero samples, and checks every later frame in sequence. Alignment is a host-observed digital round-trip offset with a prefilled playback buffer and sequential ALSA starts. It includes host timing and excludes physical converter delay. Each MIDI cable sends unique note-on/off pairs on the same MIDI channel about every 10 ms. The host checks returned bytes, ordering and complete releases per cable. MIDI timings extend through delivery to user space.

A free-running SysTick counter measures elapsed cycles per core. Only the interval asleep in WFI is discounted, with interrupts masked until the second timestamp. Interrupt handling, scheduling, instrumentation and diagnostics all count as busy. USB windows target 1 ms, audio windows one 64-frame period. Interrupts can extend the actual window. Each CDC core array reports cumulative busy µs, measured µs, highest busy fraction in thousandths and window count. Cycle totals are rounded per window. Clear before each run. Counters wrap after roughly 71 minutes of accumulated microseconds.

The stress routine burns timed intervals, including any preemption. It models bursts of occupied time and cannot predict a particular DSP patch’s cache, memory or arithmetic cost. The host checks the sampled in-stream counters separately from shutdown and records the last live snapshot before the final 400 ms tail. The host continues sample verification during the tail. Any gap over 1.8 ms in either callback stream flags the conservative timing check even when every sample matches. Interpret that flag separately from audio corruption, lost MIDI and missed audio deadlines.

## Attribution

The build uses Pico SDK 2.1.1 (`bddd20f9`), its TinyUSB checkout (`86ad6e56`) and Arm GNU 12.2.1. See [binary notices](../artifacts/NOTICES.txt) and the [project license](../../../LICENSE). The lab’s command and waveform implementations are local. Original module names in the description credit their design lineage.
