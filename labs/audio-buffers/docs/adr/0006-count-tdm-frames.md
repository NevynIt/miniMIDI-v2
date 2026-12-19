# Count TDM frames to keep audio time across the stack

The board supplying the TDM bit clock and frame sync sets the audio rate. For the three-board phrase this is A. Align the frame counters at a common start agreed with [Stack Boot](../../../stack-boot/BRIEF.md). Each board then counts the shared frame sync, one audio frame per TDM frame. The clocks keep time without a message exchange every slot.

## What the count means

Frame sync supplies the cadence. The common start gives each pulse the same number on A, B and C. Frame 3,211 falls at offset 11 in time slot 100 on all three boards, counting from zero. The same instant can have a different memory address on each board. A ring can wrap many times while the frame count advances.

Audio Buffers maps this count to [32-frame slots](0002-preconfigure-track-windows.md#one-format-across-the-stack). On each board it advances and clears the local rings. Instruments, effects and hardware adapters use the tracks without rotating them. The reference for a running call stays fixed. A later call can observe a new slot.

USB adapts to the audio clock. A [USB packet](../../../usb-descriptors/docs/design.md#timing) can [span time slots](0011-keep-wire-slot-numbers.md#reading-across-slots). The [sequencer](../../../sequencer/docs/interface.md#timing-choices) owns musical position. A transport loop or tempo change leaves the audio frame count running.

## What one slot holds

One audio frame contains one 16-bit sample per channel. The byte counts below cover the audio samples in memory. TDM also carries other channels and messages on the wire.

| Interval | Time at 48 kHz | Samples per channel | Mono | Stereo |
|---|---:|---:|---:|---:|
| One audio frame | 20.83 µs | 1 | 2 B | 4 B |
| One time slot | ⅔ ms | 32 | 64 B | 128 B |
| Two time slots | 1⅓ ms | 64 | 128 B | 256 B |
| 32 time slots | 21⅓ ms | 1,024 | 2,048 B | 4,096 B |

The local chain normally runs one processing tick per slot. Every ⅔ ms, a synth and two effects can work on the same 32 samples in sequence. A [MIDI track](0007-send-midi-in-time-slots.md) supplies its ordered messages for that tick. While TDM carries slot 100, the [target schedule](0011-keep-wire-slot-numbers.md#one-slot-in-flight) uses completed input 99 to prepare output 101.

## Configuring a TDM channel

Assign a purpose to each recurring 16-bit position at stack setup. A channel can carry mono PCM, musical MIDI, commands, replies, status or other inter-board data. Keep one physical writer per lane for the first experiments.

One channel carries 16 bits per frame × 32 frames = 512 bits, or **64 bytes per time slot**. That is 96,000 bytes per second before framing. Headers, counts and checks carried in that space consume part of it. Eight short [MIDI messages](0007-send-midi-in-time-slots.md#what-goes-across) use 32 bytes on the wire.

The [Probe Hub trial](../../../probe-hub/docs/quiet-bench-results.md#audio-buffers-and-sequencer) used eight 32-bit words per lane per frame. That gives sixteen possible 16-bit positions before reserving any for link functions. Its [test pattern](../../../probe-hub/experiments/transport.hpp#L111-L126) used specific roles for the words. Configuring the positions independently is the Audio Buffers design choice. A [buffered send](0008-buffer-transmit-bursts.md) can feed a message channel while PCM continues at the shared sample rate.

## Essential system traffic

Reserve [channel 0 on each active lane](0009-advertise-lane-maps.md) for essential communication such as Panic, channel advertisements, device parameter changes and status. Keep bulk transfers on separate capacity so sending a waveform cannot fill the path for a silence request. A musical MIDI CC still follows its musical route. A command addressed to a device uses the control path.

The [three-board wiring](../../../environment/BENCH.md#signal-ownership) gives A, B and C separate transmit lanes. In the [example assignment](../../INTERVIEW.md#example-channel-map-for-r02), each board has a system channel and one musical channel. B can address C directly while A keeps supplying the clocks.

## If work falls behind

Resume a late audio job at the current slot. Skip the missed renders. The rings still age by the elapsed number of slots. Clear each recycled region once, preserving prepared audio that is still in the window. An entire missed ring turn retires all of its previous contents.

For example, if the slot advances from 100 to 104 with three future slots, positions 104 through 107 enter the window. Clear those positions. A sound prepared for slot 103 is now one slot in the past and can still feed a delay. The [MIDI transport](0007-send-midi-in-time-slots.md) skips missed slots too.

## What the Patchbay sees

Expose assigned TDM sends as sinks on the transmitting board and receives as sources on listening boards. This applies to both audio and musical MIDI. A single transmission can supply several listeners. Each public audio port carries [one channel](../../../patchbay/docs/adr/0002-separate-patching-from-processing.md#one-audio-cable-carries-one-channel). The Patchbay connects ports. Audio Buffers moves the signal between boards.

For the three-board phrase, B patches its synth to a TDM send. C receives that sound as a local source and A can tap the very same transmission for a dry recording. DSP-VM on C mixes the incoming track with a tap into its [size 3 history](0002-preconfigure-track-windows.md#four-ring-sizes) and writes to a separate output track. For example, a tap 375 slots back adds a repeat 250 ms later. C sends the result to A for USB capture.

## Measurement boundary

Sharing a clock does not establish a processing deadline. In the [Probe Hub runs](../../../probe-hub/docs/quiet-bench-results.md#audio-buffers-and-sequencer), B and C each returned A’s timestamp and event. Four loaded trials at a 96-frame offset had no stale returns. [R02](../results/README.md) measured the synth, echo and USB path together. The same 96-frame interval per processing step covered all the injected long jobs.
