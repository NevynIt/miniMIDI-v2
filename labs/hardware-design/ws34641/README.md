# Board Live on Waveshare RP2350-USB-C 34641

[Board Live](https://ai.dweomyr.it/minimidi/configurator/hardware-design/board.html) · [Firmware Designer](https://ai.dweomyr.it/minimidi/apc-emulator/standard/planner.html?plan=build) · [Waveshare connector map](https://docs.waveshare.com/RP2350-USB-C#onboard-resources)

These are software-tested performance candidates for the two-female-socket 34641. No physical enumeration, listening, power, latency or sustained timing results are available.

![Programming and performance connections](Connections.svg)

## Choose a rack

* **WS34641-Live** connects keys and virtual instruments directly to the two registers. Use this for the first note. APC1 provides Play A/B and the 32-step editor.
* **WS34641-Steps** preserves the extra Steps and Arpeggiator nodes in the reconstructed Guided Piano rack at 108 BPM. Steps uses overdub and can continue repeating notes after key-up. Panic clears the working performance. Use Live for normal note releases.
* **WS34641-Hardware.yaml** is the portable Hardware Designer project. Both firmware projects embed it. They were reconstructed from the visible settings of wizard build 33. Save any local edits separately.

## Build and install

1. In Firmware Designer choose **Firmware → Build → Open project** and open the desired firmware YAML. Keep M1. If adapting an earlier build 33 with long rings, **Limit tracks to 8 buffers** updates the plan. Review any track that needs more history. Save the project.
2. Choose **Build · RP2350**. In **WS34641 · Play on the board**, choose **Download performance UF2**. The serial test UF2 runs diagnostic commands and can restore the MM2 USB serial workflow.
3. With the hub disconnected, plug port 6 beside the buttons into the computer. For an idle MM2 receiver use **Restart MM2 in BOOTSEL** and select the serial port. Otherwise hold BOOT while connecting port 6, then release BOOT.
4. Copy one performance UF2 to the RP2350 volume. In supported browsers **Write to BOOTSEL drive** can write it directly after checking INFO_UF2.TXT. A browser or OS can block access to a drive root or interrupt the write as the drive disappears. The file manager is the fallback. Installation replaces the current flash firmware including the MM2 serial receiver. The performance image uses the ROM BOOT button procedure for subsequent updates.
5. After the volume disappears disconnect the PC. With power off, connect a full-speed compatible hub to port 6 and the MPK and audio adapter to the hub. Connect the PC with a data cable to port 9. Both sockets share VSYS. Check the power budget and use a single supply path with no reverse current from the hub. A hub requiring negotiated Type-C host role may stay off. For standalone use, supply power through port 9 instead of the PC.
6. Open Board Live in a desktop browser with Web Serial. Choose **Connect board → miniMIDI Rack WS34641 → Enable sound**. Start at low volume. Mute the PC monitor to listen to the card alone. Closing the page leaves local processing active while power remains available.

The USB host accepts the first MIDI input, cable 0. Use channel 1 for keys and channel 10 for Kit. Set K1–K5 to absolute CC 70–74 in the MPK preset for this example. K1 selects register 1, K2 selects register 2 including off, K3–K5 switch Room, Echo and Drive at value 64. Program changes select a solo sound. Custom firmware CC bindings take precedence over this knob bank. The shipped racks contain eleven sounds. Launchpad stays in the editable plan without a hardware binding in this image.

Board Live offers an embedded APC plus detachable APC, MPK and Circuit Tracks controller tabs according to firmware capabilities. Multiple APC views share the same controller. Tap Solo or Layer before a program, or Chain before combining inserts. The instrument, LEDs, register assignments and audio are computed on the RP2350. Board Live shares the APC Live panel, PCM playback and Virtual Rig transport. Each detached instrument exchanges MIDI with the main tab. Circuit Tracks runs in controller mode.

The status light flashes blue on MIDI input. Two red pulses indicate missing USB MIDI, three indicate missing audio and four indicate a stream problem. Green indicates that the USB MIDI and audio interfaces are active. A USB audio adapter must offer a full-speed UAC1 alternate with 48 kHz stereo PCM16, synchronous or adaptive isochronous OUT and no feedback endpoint. The PC monitor carries a mono mix. Hardware compatibility, simultaneous bandwidth, root hotplug with the fixed PIO pull-up and browser background throttling need a real test. If the board starts with no PC stream, reopen the serial port or restart with the intended cables already attached.

## Architecture and replay

The native USB controller hosts the hub. PIO0 SM0–2, DMA0 and GP12/13 provide the CDC device port following R177. GP16 and PIO1 drive the LED. The system clock is 144 MHz. Core 0 services both USB ports. Core 1 runs the linked Firmware Designer Q15 rack and, if selected, the existing Standard APC1 program as a separate controller feeding the APC MIDI input. The rack consumes 32-frame blocks. A four-packet queue carries 48-frame stereo packets. The PC monitor drops packets when busy. Its audio never drives the host clock.

The first MM2 boot record at flash offset 0x20000 contains the rack and a binding table with cable IDs and program names. The optional second record at 0x40000 comes from the existing APC1 Waveshare build. Each group has a separate aligned 64 KiB SRAM allocation. The time shown by the planner estimates the rack alone. The extra controller and USB load need measurement.

MMR1 uses a CDC byte stream. PC to board messages carry 0xF5, bus, MIDI status and two data bytes. Buses 0–1 feed APC1, 2 feeds MPK, 3 feeds Tracks and 4 feeds generic keys. Bus 13 with status 0xFE maintains the session, 14 releases virtual input and 15 resets the performance. Only note and CC messages and keyboard program selection are supported. Each 128-byte return packet contains the MMR1 magic, sequence, capability flags, USB status, label address, eight rotating panel bytes, a sixteen-byte caption and 48 signed little-endian mono samples. The browser decodes the available controls. An existing MM2 diagnostic or unrelated CDC image needs a compatible runtime to use this page.

From the repository root, set PICO_SDK_PATH, PICO_TINYUSB_PATH (the APC host revision dae3f9a366bfcddbf9dcf1b48d7500286a849539) and R163_ARCHIVE (the pinned R177 base inputs/rp/dependencies.tar.gz). Build with the Pico SDK, Arm GCC, CMake and Ninja. Serve the synchronized configurator and APC web trees on ports 8115 and 8103. Use Node 22, Playwright Chromium and Python 3 with Unicorn 2.

```sh
lab=labs/hardware-design/ws34641
out=$(mktemp -d)
bash "$lab/build.sh" "$out"
cmp "$out/mpk_host.uf2" labs/apc-emulator/web/standard/designer/ws34641-host.uf2
node "$lab/export.cjs" "$lab" "$out"
node "$lab/install.mjs"
for name in Live Steps; do
  python3 "$lab/replay.py" "$out" "$out/WS34641-$name.uf2" "$out/$name.pcm"
done
node "$lab/browser.cjs" "$out/Live.pcm" "$out/monitor.png"
```

The optional project.mjs conversion takes the original 16-node build 33 YAML with the eight-buffer setting and an output directory. It assumes the node IDs of this specific fixture. Use the checked-in projects as the baseline for edits. The host template is built by build.sh. The serial template is the 2 MiB receiver from labs/apc-emulator/tests/usb-waveshare.mjs. Ship both templates and the existing APC1 UF2 with the designer and Board Live assets. Rebuild stage-standard.mjs with labs/hardware-design/bundle-stage.mjs after changing shared audio or panel code.

### Software checks · 1 January 2027

| Image | Rack group | Browser CRC for 750 blocks | UF2 file |
|---|---:|---|---:|
| Live | 57,284 B | a57ad725 | 484,864 B |
| Steps | 64,360 B | 5b590cbe | 484,864 B |

Both saved YAML files rebuilt byte-identical UF2s. The linked Cortex-M33 replay used the existing captured speaker descriptor, mock USB SDK calls and synthetic keyboard messages. It exercised the CDC parser, MPK split, concurrent virtual inputs, APC register change, effect control, startup silence and panic. The card and monitor samples matched over 52,128 frames per image. The browser replay checked fragmented serial input, nonzero Web Audio, returned pad labels, virtual tabs, four widths and disconnect. The installer used simulated idle and busy receivers and volume handles only. The original standalone APC replay still matched 241,664 frames. The wizard regression passed in isolation after a Chromium crash during concurrent compiler tests.
