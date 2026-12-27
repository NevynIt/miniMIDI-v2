# Crossing 1.5 • four standalone RP boards

Offline candidates for future authorized testing only. Never use on Delta, a partitioned board or any device with a resident updater. Match the precise board, port, UID and flash layout through ROM BOOTSEL. Export valued data first. Copy only the corresponding firmware/ UF2. Installation resets both save slots, temporary takes and boot selection. Keep the physical BOOTSEL button accessible. CDC `bootsel` and the 3.5 s watchdog provide ROM recovery. No automatic rollback.

|File stem|Target|MHz|Host D+/D−|DIN TX/RX|SD|
|---|---|---:|---|---|---|
|waveshare_rp2040_pizero|Waveshare PiZero 16 MiB|120|6/7|0/1|SPI0 GP18–21|
|r9_weact|WeAct RP2350B QFN80 standalone Arm secure 16 MiB|144|16/17|32/33|SPI1 GP10–13|
|waveshare_rp2040_zero|Waveshare Zero 2 MiB|120|6/7|0/1|SPI1 GP10–13|
|yd163|YD-RP2040 ≥2 MiB, generic 03h /4|120|16/17|0/1|SPI1 GP10–13|

Use native USB for CDC commands, MIDI, stereo capture and the read-only factory disk. Start stopped and silent. Send one command per line and wait for replies. Optional host needs separately protected power and isolated VBUS. DIN requires a MIDI interface. Only PiZero supports peer or isolated HAT. **Never seat the HAT directly.** Follow WIRING.md and power down to change wiring.

## First performance
1. From a fresh factory boot send `id`, then `prepare tape` while stopped. This explicitly erases the two temporary one-second takes. Allow time for flash operations.
2. Select the board's stereo recording endpoint at 48 kHz, 16-bit. Send `on`, then `pc` once the stream is open. An alternate-setting change disarms the stream.
3. Send `concert`. Leave controls alone for about 6.34 seconds of score time. It plays the pinned actions from the first Tines attack through the split keyboard, page turns, recording, Wood and Dusk, print, unload, Velvet overdub, unplug, Panic and new attack. It occupies the factory player and changes the working score. Use a fresh boot for each run, before enabling host or DIN.
4. Send `loop` for the overdub. Send `stop`, `undo`, `loop` to hear the original. To retain both versions, save **before** Undo. `panic` or `off` ends performance, clears queued PCM and stops the peer. Use `on` and explicitly rearm the desired sink to resume.
5. For a single local note instead, send `on`, `pc`, `note 1 60 101` then `note 1 60 0`. There is no onboard speaker path. `id` reports the active and boot slots, enabled mask, input and error counts, late blocks, maximum tick time in microseconds, peer gaps and diagnostic. `clear` clears the diagnostic. `reboot` restarts. `bootsel` enters ROM. A watchdog timeout after 3.5 seconds selects ROM on restart.

## Playing and saving

| Control | Effect |
|---|---|
| `load 10`, `unload 10`, `program 1 2 0` | Load or release a slot, or choose Brass on slot 1. Sound numbers 0–6 select Tines, Script, Brass, Cascade, Velvet, Kit or Hybrid. Last argument 1 selects alone. |
| `voices 1 1 4`, `streams 3` | Set minimum and maximum DSP voices. Stream bits 1 and 2 select Wood on 15 and Dusk on 16. Use 0 to release both. |
| `map 1 3`, `map 1 1` | Map channel 1 to internal cables 1 and 2, then restore 1 alone. Masks use decimal. Input 0 maps System. Release held keys before changing routes. |
| `play`, `seek 5`, `record 2`, `end`, `stop` | Start transport, seek to a one-based step, overdub zero-based lane 2, finish MIDI recording, or stop score and tape. |
| `print`, `dub`, `loop`, `undo` | After `prepare tape` and `on`, print one second of Main. Request one overdub at the next wrap. Stop before Loop or Undo. |
| `save 1`, `boot 1`, `reboot` | With transport stopped and sound off, save a copy, independently choose it at boot, then restart. Slot 0 always holds factory. Slots 1 and 2 each fit 524,288 bytes. |
| `sd`, `import 2`, `sd off` | Open the card read-only, copy root `CROSSING.MMP` to slot 2, unmount. Use `boot 2` and `reboot` to play that project. Use a small FAT card with 512-byte sectors. No exFAT. |
| `get 1 0` | Read up to 48 bytes of slot 1 as hex. Increase the byte offset by 48 until `end`, concatenate and decode. Compare MMP1 section checksums before relying on an export. |


Use `mute` and `unmute` to gate player PCM while transport continues. Stop playback and finish recording before `length 0 8`, `length 4 16`, `chain AAEEA`. Scenes 0–4 are A–E, lengths 1–32 steps, chains 1–8 letters across all lanes. Save after edits. Unsaved changes and unfinished takes are lost on restart.

## External sounds

Check SHA256SUMS before copying R179/CROSS15.BIN to the root of a FAT SD card. Mount while stopped with audio endpoints closed using `sd` then `banks`. Keep that card present through reboot. This reserves the reader and excludes host, peer and further imports. Use `gm 1 40` for Violin in slot 1. Indices 0–127 are GM programs and 128–135 are kits. Pocket replaces the factory kit samples. Play using native USB. Stop and close streams, then `off`, `save 1`, `bankboot 1`, `reboot`. A missing card at bank boot leaves factory stopped with a diagnostic. Restore the card and reboot. Use ordinary `boot 0` to clear the dependency. To try other songs, copy one R178/pack MMP to the card as CROSSING.MMP and import before mounting banks.

Save and import overwrite only the requested inactive, unselected slot. Always keep an independent backup. Both take and project writes use internal flash. The SD bank is read-only. Flash writes and synchronous SD reads can stall USB. No sustained timing guarantee.

## Connections
- Native cable A defaults to ordinary channels 1–16 (`native 101`). Select `native 102` for APC A keys or `native 104` for the saved P85 profile. Cable B carries APC A panel gestures and feedback. `lights 0` or `lights 1` reads 73 key colours for a companion UI. `midi 101 144 60 92` sends a message through an attached role. Send its matching release. `din` and `din off` control the listed UART pins for suitable MIDI circuitry.
- Use the listed PIO USB pins (J2 on PiZero). Send `host`. Inspect `port 0 0` and subsequent zero-based node and option indices. Kinds 0–5 are MIDI in, MIDI out, audio in, audio out, storage and panel. Use `bind ROLE EPOCH OPTION` with the reported epoch. For APC B bind 105 to cable 0 input and 106 to cable 1 panel. For P85 use 104. Free 101 by changing native role first if using a generic host keyboard. `state ROLE` and `forget ROLE` inspect and retire a route. Reconnection uses descriptors and socket within this boot. Reconfirm after moving devices.
- Bind 205 only to the supported fixed-rate 001f/0b21 stereo output and explicitly `arm 1000` for one second, maximum 16,000 ms. Reconnection stays muted. Storage role 206 reserves a host device. File import uses microSD. Arbitrary host audio, host microphones, outbound P85 programs and general MIDI Thru are outside this console.
- **HAT mode** requires the R162 interposer, SPI1 display and dedicated MCP23008 at 0x20 on I²C0 GP4/5. With isolation confirmed, `hat isolated` enables the panel. `hat status` reports a lost expander. The write-only glass cannot report absence. K1 toggles sound, K2 transport, K3 Panic. Up and Down change views. Left and Right select pitch, channel or stopped cursor. Center holds a note or toggles the pressed step on lane 2. Playback follows rows of four. `hat off` retains the reservation.
- **Peer mode** requires the HAT interposer removed with power off, one base and one follower on verified R146 wiring. I²C0 GP4/5 at 0x36, TDM GP8–11, local I²S GP12–15. Use `link follower` then `link base` on the respective units, or `link off`. Peer mode needs both PIO banks and DMA0–3. It excludes J2 host, HAT and live SD reads. Power off before changing the wiring, even after a failed request.
- Main feeds eligible sinks. `route FROM TO 1` adds a stereo route, 0 removes it. Main is 1, native output 201, optional native input 202 after `monitor`, host speaker 205. TDM send/return are 90896/90897 and codec send/return 90898/90899. Check both endpoints are attached. A return to its own device is refused.
