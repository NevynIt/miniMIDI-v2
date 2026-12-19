# Let each output read the track when it runs

Run jobs cooperatively on each core, without an RTOS or a barrier between cores at every slot. A job sees earlier edits to a [shared track](0004-writable-circular-tracks.md) when it reads. Keep the timing of reads and writes audible, as it is when patching a modular instrument.

## What goes out

Normally, leave samples alone while an output reads them. Each destination takes what it reads. If TDM takes a snare hit, a processor inverts it and USB then takes the same hit, the two outputs can have opposite polarity. An edit during a transfer can even affect just the tail of the hit. Already copied samples stay as they were. There is no common snapshot, lock or retry to force the outputs to agree.

The relevant moment is when the output reads the track. For a packed TDM stream that may be when a job fills a transmit buffer. If DMA reads the track directly, it is when DMA fetches the individual words. Scheduling a transfer alone says nothing about which samples have been fetched.

When both CPU cores can edit the same samples, use a defined way to share them. A [C++ data race](https://eel.is/c++draft/intro.races) can make the program’s behaviour undefined. Keeping individual reads and writes valid still lets a late edit change part of a phrase.

## Changing a cable

During slot 100 a synth prepares slot 103 on its source track. A player disconnects it during 101. If the [cable edit](../../../patchbay/docs/adr/0002-separate-patching-from-processing.md#change-cables-together-at-the-next-tick) takes effect before the Patchbay routes 103, the disconnected destination gets nothing from that source. If 103 already reached the destination track, the edit leaves it there. A subsequent write can still change samples the output has yet to take.

## Evidence from miniMIDI

- The [original application](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/App.cpp#L128-L191) visits modules in registration order, calling each module’s `Tick()` and `Test()` together. Core 0 handles services including USB. Core 1 visits sequencer, synth and DSP. The [stereo test](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp#L34-L100) actually generates audio on core 0 two slots ahead. Its [interval check](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/App.h#L31-L54) coalesces missed intervals into a single call.
- The [original USB callback](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp#L273-L285) interleaves left and right samples into `buffer_out`, advances the slot and calls `tud_audio_write()`. A later edit to either track cannot affect samples already packed.
- In the lab’s Pico SDK 2.1.1, [TinyUSB’s audio write](https://github.com/hathach/tinyusb/blob/86ad6e56c1700e85f1c5678607a762cfe3aa2f47/src/class/audio/audio_device.c#L884-L896) [copies accepted bytes into a FIFO](https://github.com/hathach/tinyusb/blob/86ad6e56c1700e85f1c5678607a762cfe3aa2f47/src/common/tusb_fifo.c#L155-L183) before returning. The [audio class](https://github.com/hathach/tinyusb/blob/86ad6e56c1700e85f1c5678607a762cfe3aa2f47/src/class/audio/audio_device.c#L1028-L1047) and [Pico driver](https://github.com/hathach/tinyusb/blob/86ad6e56c1700e85f1c5678607a762cfe3aa2f47/src/portable/raspberrypi/rp2040/rp2040_usb.c#L125-L140) stage those bytes for USB. Delivery to the host is a later event.
- The newer USB lab already copies the rendered block into its [capture queue](../../../usb-descriptors/firmware/device.cpp#L345-L346) when the producer [pushes it](../../../usb-descriptors/src/audio.hpp#L16-L25). The [USB callback](../../../usb-descriptors/firmware/device.cpp#L981-L1010) takes samples from that queue. Here the producer’s copy determines what USB can hear.
