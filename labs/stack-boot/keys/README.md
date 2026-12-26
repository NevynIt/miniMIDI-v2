# Waveshare 34641 · APC + Keys

Direct R184 follow-up. Flash WS34641-APC-Keys.uf2 to the same board. Keep the existing CROSS15.BIN. Connect the hub and devices before power as in R184. Boot stays silent until input. One APC Key 25 mk2 and one ordinary USB MIDI keyboard on cable zero can play independently or together. Normal MIDI replaces the dedicated P85 interpretation on this input. APC controls, lights, paused Save and factory recall are retained.

The ordinary keyboard addresses slots 1–16 by channel. The first note loads a default only for an inactive slot. Existing song selections win. 1/7/14 FM Tines, 2/15 and 3/16 Pocket samples, 4 Glass, 5/12 FM Brass, 6/13 Velvet, 8 Script, 9 Hybrid, 10 drums, 11 Cascade. Try drum notes 36, 38 and 42. Without the pack the eight embedded drum sounds repeat and five have shorter tails. Flash contains the three melody samples plus kick, snare and hat at full length even when the pack is present.

Steady green means armed, short blue means note-on received. Grouped flashes every 2.4 seconds indicate missing keyboard or APC (2), missing compatible card (3), fault (4) or paused (5). Card matching now uses interface, alternate and endpoint from the descriptor. Requires a recognized stereo 48 kHz PCM16 USB output with 192–384 byte packets and no feedback. No sample rate negotiation. Unsupported or late sticks can leave the built-in project active. Restart with the intended medium connected to load it.

From labs/stack-boot/keys run bash build.sh then bash test.sh with the R184 dependencies and staged R178 pack. See results for software-only checks. Each channel tested independently, with and without a factory stick. Peak values are digital samples. No physical enumeration, listening or sustained polyphony claim. Embedded Pocket samples derived from R178 pack under its MIT license.

## Phone console

Try WS34641-Lua-CDC.uf2 first. This exposes just CDC to the phone while the native hub still hosts the APC, MPK, drive and audio device. WS34641-Lua.uf2 exposes both CDC and MIDI to the phone. The USB product is miniMIDI Lua. Use one supply, the PIO data connection to a phone in USB host mode. Connect from cold with a known data cable. USB charging alone does not demonstrate a data link.

The end of each 2.4 second LED cycle shows the PIO handshake for 350 ms. Yellow means reset observed, magenta means SETUP seen, cyan means USB configured. No special pulse means neither step observed. Reset and SETUP are the last observed stage, not a cable detector. Configured does not imply the serial app has opened the port. The other flashes still describe the native hub. Two means no controller, three means no suitable card. The card can now arm without a keyboard.

Use Serial USB Terminal on Android, select the USB device, allow access, send lines with LF at 115200 8N1. Start with scan before and after pressing a key. rx counts USB MIDI packets before routing, notes counts note attacks and last gives status, key and velocity in hex. keys reports the bound keyboard. card and iso report the audio route and stream. A nonzero peak is internal audio only. Commands include state, mute, enable, panic, resume and help.

The lua prefix runs a fresh Lua 5.4.8 chunk per line, 32-bit numbers, 16 KiB allocator and 2000-instruction hook. Only note, state and scan are installed. Use return for a reply. No filesystem, print, OS or persistent globals. Use short lines under 239 bytes.

    lua return scan()
    lua return 6*7
    lua return note(1,60,50)
    lua return note(1,60,0)

For the CDC build use CDC_ONLY=1 bash build.sh and CDC_ONLY=1 python3 audit.py. Requires the extracted r44/build/lua-5.4.8. Software tests exercise synthetic MIDI traffic, alternate cable numbers and Lua in a host harness. Neither MPK model descriptors nor physical phone enumeration verified.
