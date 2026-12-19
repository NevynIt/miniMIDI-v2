# Keep the wire slot number on every receiving track

When B transmits slot 100, both A and C put the samples in slot 100. The [shared frame count](0006-count-tdm-frames.md#what-the-count-means) identifies those samples even if C finishes unpacking them during slot 101. Labelling them by the time a job happened to run would shift one listener relative to another.

Each board keeps its own [track ring](0002-preconfigure-track-windows.md#four-ring-sizes). A can use size 0 for B’s dry sound and C can use size 3 for the same transmission. Keep filling configured receive rings even when the local patch has no listener. A newly connected echo can use whatever history has accumulated since activation or the last [Panic](0010-resume-the-rig.md#what-panic-clears).

## One slot in flight

Take the working layout on C with slot 100 on the wire. The smallest ring covers 96 through 103. Larger rings keep older history as well. The input and output are separate tracks sharing the same clock.

| Track on C | 96–98 | 99 | 100 | 101 | 102–103 |
|---|---|---|---|---|---|
| From B | History | Latest complete input once unpacked | Receiving | Future | Future |
| To A | History | Previous output | Sending | Prepare next output | Available for later work |

Slot 100 is the **blind spot** for ordinary live processing. A processor can still [play with the whole ring](0004-writable-circular-tracks.md). Reading 100 can expose a partial input, and writing 100 can miss the [output’s actual read](0005-cooperative-playback.md#what-goes-out). A local chain can pass 101 from one processor to the next in execution order during the same tick.

An [early miniMIDI version](https://github.com/NevynIt/miniMIDI/blob/9359436d5cf6137abbd656464a5a588884ff2297/src/mod_DSP.h#L66-L74) put DSP at zero. USB [read the previous output](https://github.com/NevynIt/miniMIDI/blob/9359436d5cf6137abbd656464a5a588884ff2297/src/mod_USB_Audio.cpp#L171-L176) and [filled the following input](https://github.com/NevynIt/miniMIDI/blob/9359436d5cf6137abbd656464a5a588884ff2297/src/mod_USB_Audio.cpp#L218-L225). Here zero on the shared timeline means the period in flight. Changing that reference explains which side uses the older samples.

## Following a sample

Suppose B sends a click at sample 11 of slot 100 and C mixes dry sound with an echo. The table follows the dry component.

| Slot on the wire | What C can do | What A can do |
|---|---|---|
| 100 | Receive B 100 while using B 99 to prepare C 101. | Receive B 100 directly. |
| 101 | Use B 100 to prepare C 102, keeping the click at sample 11. | Read the direct click from B 100 once unpacked. |
| 102 | Transmit C 102. | Receive C 102. |
| 103 | Continue with the next input. | Read C 102 and, for an [aligned comparison](0003-selectable-latency-compensation.md), B 100 from history. |

B 100 and C 102 are **64 frames apart, or 1⅓ ms**. Both listeners received B 100 at the same time. The delay comes from turning a completed input into a later output. For a 250 ms echo, C mixes input slot `t` with `t − 375` into output `t + 2`. The click appears in C 102 and repeats in C 477. The 375-slot gap survives the processing delay.

## What has to fit

After the last frame of 99 there is **one slot, at most ⅔ ms**, before 101 begins. Finish unloading and unpacking 99, run the local chain and prepare the packed output for 101 before DMA starts fetching it. [Transmit DMA can read ahead](../../../probe-hub/experiments/transport.hpp#L36-L53). Any remaining receive work and that head start reduce the available time.

Slide 12 of [DSP Buffers.pptx](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref/DSP%20Buffers.pptx) allowed [four buffer periods](../../../dsp-vm/docs/original-buffers.md#what-the-delay-estimate-covers). Giving each operation a whole period here would receive 99, unpack during 100, process during 101, pack during 102 and transmit 103. The two-slot target keeps the separate I/O buffers and fits all three jobs into the intervening period.

The [Probe Hub trials](../../../probe-hub/docs/quiet-bench-results.md#audio-buffers-and-sequencer) checked individual timestamp returns. Loaded trials saw stale data at 32 frames and four clean sets of returns at 96 frames. The later [R02 measurements](../results/README.md) tested the 64-frame turnaround above and two longer settings. [R02 defaults to +2](0013-use-two-slots-for-r02.md). During 100 it prepares 102 from 99.

## Reading across slots

An audio track presents consecutive samples for one channel. This applies to physical inputs and outputs as well as local signals. A slot groups work in time. There is no header or gap between successive groups of 32 PCM16 samples, each 64 bytes. TDM, USB and I²S adapters pack channels for their hardware and unpack them on reception.

For example, start a USB capture at the beginning of a completed slot 96. Two nominal 1 ms packets carry three slots.

| USB packet | Samples from each track | Mono | Stereo |
|---|---|---:|---:|
| First | All 32 of 96 and the first 16 of 97 | 96 B | 192 B |
| Second | The last 16 of 97 and all 32 of 98 | 96 B | 192 B |

The [original USB adapter](../../../dsp-vm/docs/original-buffers.md#what-ran-in-the-original-code) used fixed 48-frame transfers. The [USB lab](../../../usb-descriptors/docs/design.md#timing) already handles 47, 48 or 49 frames per capture packet. Advance through the samples by the actual count. Slot boundaries need no special handling. At the physical end of a 256-sample ring, a 48-sample read starting at index 240 takes indices 240–255 and 0–31. The [buffering layer](../../../dsp-vm/docs/adr/0018-device-local-audio-tracks.md) presents one continuous sequence.

First try the track rings themselves for buffering between the stack and USB. Keep an independent sample position for each USB direction and the packet storage the adapter and [TinyUSB](0005-cooperative-playback.md#evidence-from-minimidi) need. Capture must use completed input before it gets recycled. A size 0 ring retains four past slots, about 2.67 ms, including the samples needed to fill the packet. Measure the margin under load before deciding whether to add an application queue.
