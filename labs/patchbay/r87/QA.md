# First Keys browser checks

Run a local file with the network disabled and a second pass through the existing lab server. Block media, MIDI device APIs and playback. Compare with the native packets and PCM in the headless verifier.

Run `node tests/sound.cjs` from the parent lab for the separate opt-in check. Verify the local mute leaves the external preview playing, the saved split auditions each side, empty routes stay silent, and the two receivers differ after reconnecting. Use muted Chromium with a silent Web Audio sink.

| Interaction | Observable check |
| --- | --- |
| Factory and six boot choices | Buttons show the selected setup. Read the corresponding explanation. Verify 10, 3 or 0 streams, the split cable, local mute, an empty graph across hotplug and invalid setup recovery. |
| Tap white and black notes, hold A and L, change channels, release under sustain | Check latch, matching releases, two C4s, waveform, MIDI readout and channel lamps. Mute and unmute during a held note without another attack. |
| Pull each plug while held and reconnect | Inspect missing and pending paths, the surviving player, silent return and the two cleanup messages from a powered receiver. |
| Run the cable comparison and interrupt it | Both actual replays should hold the stage note while unplugged. One C4 remains with lost cleanup and zero after recovery. Interrupt with Panic. |
| Panic and Resume, Escape, focus loss and reboot | Latch silence and clear the two players. Return without replay. |
| Expand event details and download evidence | Check the selected packets, frame numbers, independent summary and exact replay bytes. Verify the offline copy from the hosted page. |
| Enter the hosted page directly and via Patchbay | Click the symbol and use Enter on the wordmark to reach the Labs index. Test the relative link back to the editor. |
| Inspect desktop, narrow tablet and phone layouts | Capture initial, held, unplugged, muted and empty states. Confirm controls are operable, path ends meet their ports and text fits from 320 to 1440 pixels. |
