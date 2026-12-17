# miniMIDI USB lab

The computer is the host. Audio directions use the musician’s view from the computer.

## Language

**USB profile**
The set of functions, formats and connections a miniMIDI device presents to the host.

**Playback**
Audio sent from the computer to miniMIDI.

**Capture**
Audio sent from miniMIDI to the computer.

**Stereo pair**
Two adjacent audio channels routed together as left and right in one direction. Multiple pairs can share one device.

**4×4 audio**
Four **playback** channels and four **capture** channels, forming two **stereo pairs** in each direction.

**Audio clock**
The time reference that determines when each audio frame is due. Both **playback** and **capture** share this timeline.

**USB audio feedback**
The rate information the device sends to the host so **playback** can follow the device’s **audio clock**.
_Avoid_ calling **digital loopback** feedback.

**Digital loopback**
The return of **playback** audio to the corresponding **capture** channels inside miniMIDI.

**Virtual MIDI cable**
An independently addressable MIDI path within the USB connection. Each cable carries its own set of MIDI channels.
_Avoid_ calling a cable a MIDI channel.

**CPU headroom**
The extra work a core sustained within a stated time budget while the USB workload and audio deadlines still held.
_Avoid_ treating average idle time as headroom.
