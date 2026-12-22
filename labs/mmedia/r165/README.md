# Crossing v1 on Waveshare RP2040-PiZero

R165 is an offline integration candidate. The [build record](build-record.md) separates the musical comparison from physical commissioning. The staged package contains one target image, `Crossing-RP2040-PiZero.uf2`. Start headless. **Never plug the LCD HAT straight into this RP board.** Its stock buttons can ground active signals even with the display disabled. See the [isolated wiring](WIRING.md) in the handoff.

## First performance

For a later authorized bench only. Verify a standalone Waveshare RP2040-PiZero with free application flash, no resident updater and no overlapping media. Confirm its identity and exact USB port through BOOTSEL. With the board in ROM mode, copy only the matching verified UF2 to its RP2040 volume. Installation replaces the application **and resets both project slots, the boot choice and tape scratch**. Export valued saves first. Keep physical BOOTSEL accessible. Leave the travel installation alone until a bench is assigned.

Use **J1 native USB** to a host. Open CDC with one ASCII command per line, wait for the reply, and keep speakers muted during digital checks. The board starts with no sound, no recording and stopped transport. The read-only USB disk contains the factory project and a short guide. It never shares live SD contents.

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
| `sd`, `import 2`, `sd off` | Open the card read-only, copy root `CROSSING.MMP` to slot 2, unmount. Use `boot 2` and `reboot` to play that project. Use a small FAT card with 512-byte sectors. No exFAT or live card streaming. |
| `get 1 0` | Read up to 48 bytes of slot 1 as hex. Increase the byte offset by 48 until `end`, concatenate and decode. Compare MMP1 section checksums before relying on an export. |

Save and import overwrite the **specified inactive destination**, including an older copy there. Neither can overwrite the active project or the selected startup slot. Use `boot 0` and restart to free a slot. Keep an independent copy. A failed transfer can leave the destination incomplete. Boot validates the chosen MMP1 and falls back to factory on failure. Two alternating preference sectors protect the last completed choice. SD blocks above the 32-bit byte offset limit are refused. The SPI0 reader uses GP18–21. Flash writes and SD access can delay USB service.

## Connections

- Native cable A defaults to ordinary channels 1–16 (`native 101`). Select `native 102` for APC A keys or `native 104` for the saved P85 profile. Cable B carries APC A panel gestures and feedback. `lights 0` or `lights 1` reads 73 key colours for a companion UI. `midi 101 144 60 92` sends a message through an attached role. Send its matching release. `din` and `din off` control UART0 GP0/1 for suitable MIDI circuitry.
- J2 is optional PIO USB on GP6/7. Send `host`. Inspect `port 0 0` and subsequent zero-based node and option indices. Kinds 0–5 are MIDI in, MIDI out, audio in, audio out, storage and panel. Use `bind ROLE EPOCH OPTION` with the reported epoch. For APC B bind 105 to cable 0 input and 106 to cable 1 panel. For P85 use 104. Free 101 by changing native role first if using a generic host keyboard. `state ROLE` and `forget ROLE` inspect and retire a route. Reconnection uses descriptors and socket within this boot. Reconfirm after moving devices.
- Bind 205 only to the supported fixed-rate 001f/0b21 stereo output and explicitly `arm 1000` for one second, maximum 16,000 ms. Reconnection stays muted. Storage role 206 reserves a host device. File import uses microSD. Arbitrary host audio, host microphones, outbound P85 programs and general MIDI Thru are outside this console.
- **HAT mode** requires the R162 interposer, SPI1 display and dedicated MCP23008 at 0x20 on I²C0 GP4/5. With isolation confirmed, `hat isolated` enables the panel. `hat status` reports a lost expander. The write-only glass cannot report absence. K1 toggles sound, K2 transport, K3 Panic. Up and Down change views. Left and Right select pitch, channel or stopped cursor. Center holds a note or toggles the pressed step on lane 2. Playback follows rows of four. `hat off` retains the reservation.
- **Peer mode** requires the HAT interposer removed with power off, one base and one follower on verified R146 wiring. I²C0 GP4/5 at 0x36, TDM GP8–11, local I²S GP12–15. Use `link follower` then `link base` on the respective units, or `link off`. Peer mode needs both PIO banks and DMA0–3. It excludes J2 host, HAT and live SD reads. Power off before changing the wiring, even after a failed request.
- Main feeds eligible sinks. `route FROM TO 1` adds a stereo route, 0 removes it. Main is 1, native output 201, optional native input 202 after `monitor`, host speaker 205. TDM send/return are 90896/90897 and codec send/return 90898/90899. Check both endpoints are attached. A return to its own device is refused.

## Reproduce offline

Use the staged R165 directory. `bash verify.sh` checks SHA-256, reconstructs the SDK build, audits each page, byte-compares the UF2 and runs the native, WASM and simulated I/O tests. To retain the ELF and run the optional Cortex-M0 test with Unicorn 2.1.4 available on PYTHONPATH, use a fresh directory outside the lab.

```sh
export WORK=$(mktemp -d)
export PICO_SDK_PATH=/opt/pico-sdk
SAN=1 bash verify.sh
python3 -B emulate.py "$WORK"
```

Tested with Linux x86-64, GNU Arm 12.2.1, GCC 12, local picotool, Pico SDK `bddd20f928ce76142793bef434d4f75f4af6e433` including TinyUSB submodule `86ad6e56c1700e85f1c5678607a762cfe3aa2f47` for FatFs R0.15, CMake, Ninja, Bash, GNU tools, Python 3 and Node 22. The actual USB stack comes from R163. No fetch. In the lab checkout use the same commands with PARITY pointing to the R162–164 parent. After committing, `bash stage.sh /fresh/export/path` packages the verified build and pinned packages. The extra binaries inside the dependency archive are upstream checks. Only the top-level UF2 is the R165 application.
