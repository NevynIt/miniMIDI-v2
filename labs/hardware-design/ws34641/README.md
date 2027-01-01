# Board Live on Waveshare RP2350-USB-C 34641

[Board Live](https://ai.dweomyr.it/minimidi/configurator/hardware-design/board.html) · [Firmware Designer](https://ai.dweomyr.it/minimidi/apc-emulator/standard/planner.html?plan=build) · [Waveshare connector map](https://docs.waveshare.com/RP2350-USB-C#onboard-resources)

For the **RP2040-PiZero**, see [wizard checks, installation, MIDI assignment and replay](PiZero.md). The boards share the performance runtime. The two-female-socket 34641 uses different pins and memory settings. A user reported hearing audio on a WS34641 with a USB sound card. Sound quality, the PC monitor and current multi-device firmware need physical verification.

![Programming and performance connections](Connections.svg)

## Native PC port · current wizard default

Use port **6 beside BOOT** for installation, Board Live and USB MIDI. Port **9** is the PIO host on GP12/13 for the hub, MPK and UAC1 adapter. Attach the hub before startup. The existing Live and Steps YAML fixtures below retain the original opposite roles. Check the hardware section when opening saved projects.

The reference MPK mini mk3 preset uses channel 1, CC 1–8 and pad notes on channel 10. Assign knobs per source in **Firmware → Build → Rack → MIDI controls**. The firmware now takes CC assignments from the rack. Recreate any previously implicit knob actions when rebuilding an older project. Board Live assigns each USB MIDI input cable separately. See [the common routing notes](PiZero.md#build-the-instrument). The native PC build drains pending PIO transfer completions before submitting the next audio packet. Listen separately to the USB card and PC monitor to isolate audible gaps.

The native PC template reuses the pinned R163 PIO source and the [R112](../../usb-descriptors/r112/README.md) DATA0 stereo OUT transfer sequence through TinyUSB endpoint submission. The private build removes the old test callbacks, accommodates 192-byte PCM frames with a 16-bit encoded length and budgets 24 endpoint entries. R112 measured Alpha. The WS34641 build has software checks only.

Build with a separate output directory and the SDK inputs below.

```sh
lab=labs/hardware-design/ws34641
out=$(mktemp -d)
WS_PIO_HOST=ON bash "$lab/build.sh" "$out"
cmp "$out/mpk_host.uf2" labs/apc-emulator/web/standard/designer/ws34641-pio-host.uf2
PIANO_OUT="$out/Rack" node "$lab/from-scratch.cjs"
python3 "$lab/replay.py" "$out" "$out/Rack.uf2" "$out/Rack.pcm"
```

The wizard and Firmware Designer generated identical UF2 files. The current native-device replay matched 47,808 frames with mocked USB calls. Physical enumeration, sustained transfers and hotplug remain unverified.

## Earlier native-host fixtures



* **WS34641-Live** connects keys and virtual instruments directly to the two registers. Use this for the first note. APC1 provides Play A/B and the 32-step editor.
* **WS34641-Steps** preserves the extra Steps and Arpeggiator nodes in the reconstructed Guided Piano rack at 108 BPM. Steps uses overdub and can continue repeating notes after key-up. Panic clears the working performance. Use Live for normal note releases.
* **WS34641-Hardware.yaml** is the portable Hardware Designer project. Both firmware projects embed it. They were reconstructed from the visible settings of wizard build 33. Save any local edits separately.

## Live notes and automatic recording

New wizard racks with **Make a sequence** start in **Live**. Steps passes the incoming gate and velocity through and leaves its sequence memory intact. APC1 can still record and play its own 32 steps. Check **Record and repeat every note automatically** only for continuous overdub. At 108 BPM a 32-step cycle lasts 4.44 seconds. Panic clears the working loop. Saved racks keep their explicit mode. In Firmware Designer choose **Design → Steps → Mode → Live** to update a previously saved overdub project and then rebuild. Mode 5 is Live. Mode 2 is Overdub. The same generated C++ runs in the browser and the performance image.

## Build and install the earlier fixtures

1. To start from an [empty wizard](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html), select Play a synth, Make a sequence, Bridge MIDI, Process MIDI, USB host, Computer connection and USB audio out to DAC. Choose Waveshare RP2350-USB-C marked **Performance UF2**. In Music choose APC Key 25 mk2, MPK mini mk3, Launchpad grid and Circuit Tracks. Enable the MPK pad split, set 108 BPM, replace Filter with Arpeggiator and choose the desired sounds and effects. The board selection supplies the USB routes only. Alternatively, open the [full wizard selection](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html?bench=33&surfaces=mpkMini3,launchpad,circuitTracks&mpkKit=1&sounds=sound.piano,sound.fm-bell,sound.chime,sound.gong,sound.drone,sound.koto,sound.halo,sound.kit,sound.kalimba,sound.organ,sound.flute,sound.choir&effects=room,echo,drive&midi=arp&goals=seq,bridge&tempo=108). Keep build 33, choose **Choose music**, confirm the MPK pad split, then open **Try & build**. Choose **Build performance firmware** for a direct UF2 or **Open in Firmware Designer** for the editable plan and installer. In an existing planner session use **Firmware → Build → Open project** with **WS34641-Steps.yaml**.
2. In Firmware Designer choose **Build · RP2350**. In **WS34641 · Play on the board**, choose **Download performance UF2**. The build preserves track history. To change it use **Memory → Buffers / track**. Projects previously saved with eight buffers retain that choice. Both included projects use sixteen.
3. With the hub disconnected, plug port 6 beside the buttons into the computer. For an idle MM2 receiver use **Restart MM2 in BOOTSEL** and select the serial port. Otherwise hold BOOT while connecting port 6, then release BOOT.
4. Copy one performance UF2 to the RP2350 volume. In supported browsers **Write to BOOTSEL drive** can write it directly after checking INFO_UF2.TXT. A browser or OS can block access to a drive root or interrupt the write as the drive disappears. The file manager is the fallback. Installation replaces the current flash firmware including the MM2 serial receiver. The performance image uses the ROM BOOT button procedure for subsequent updates.
5. After the volume disappears disconnect the PC. With power off, connect a full-speed compatible hub to port 6 and the MPK and audio adapter to the hub. Connect the PC with a data cable to port 9. Both sockets share VSYS. Check the power budget and use a single supply path with no reverse current from the hub. A hub requiring negotiated Type-C host role may stay off. For standalone use, supply power through port 9 instead of the PC.
6. Open Board Live in a desktop browser with Web Serial. Choose **Connect board → miniMIDI Rack WS34641 → Enable sound**. Start at low volume. Mute the PC monitor to listen to the card alone. Closing the page leaves local processing active while power remains available.

The earlier binary fixtures use the first MIDI input and cable 0. Their original K1–K5 controls used CC 70–74. Newly built images use explicit CC modules. Match the knob numbers to the controller preset. Launchpad remains a simulation choice.

Board Live offers an embedded APC plus detachable APC, MPK and Circuit Tracks controller tabs according to firmware capabilities. Multiple APC views share the same controller. Tap Solo or Layer before a program, or Chain before combining inserts. The instrument, LEDs, register assignments and audio are computed on the RP2350. Board Live shares the APC Live panel, PCM playback and Virtual Rig transport. Each detached instrument exchanges MIDI with the main tab. Circuit Tracks runs in controller mode.

The status light flashes blue on MIDI input. Two red pulses indicate missing USB MIDI, three indicate missing audio and four indicate a stream problem. Green indicates that the USB MIDI and audio interfaces are active. A USB audio adapter must offer a full-speed UAC1 alternate with 48 kHz stereo PCM16, synchronous or adaptive isochronous OUT and no feedback endpoint. The PC monitor carries a mono mix. Hardware compatibility, simultaneous bandwidth, root hotplug with the fixed PIO pull-up and browser background throttling need a real test. If the board starts with no PC stream, reopen the serial port or restart with the intended cables already attached.

## USB MIDI bridge

Select **Bridge MIDI** in Goals. The wizard wires the surfaces to **MIDI monitor** before the sequencer and filter. The compiled Firmware Designer rack determines the connection. In a saved project the first MIDI or display sink must be a connected, active MIDI monitor. Rebuild the performance UF2 after editing the route. An older image stays unchanged.

* **Direct rack events** preserve selected channels and short taps. The MPK split passes keys on 1 and pads on 10. Notes outside the local filter still reach the PC. The direct MM2 path handles notes, controller changes, pressure, program changes, pitch bend, song position, clock, start, continue and stop. The virtual APC contributes notes from the compiled panel. The upstream rack does not carry SysEx.
* **Processed notes** follow changes in the first velocity window on channel 1. This applies when the sink depends on a processor or a surface without direct event mapping, including the Launchpad in the older Live and Steps projects. Omit Launchpad for the direct MPK, APC and Circuit Tracks configuration.
* **Bridge off** leaves the Board Live serial interface on the PC port.

On the PC select **miniMIDI Rack WS34641** as a MIDI input. The USB MIDI class works independently of the browser and the Board Live audio monitor. In the opposite direction, MIDI sent to PC port 1 goes to cable 0 of the first writable USB MIDI interface on the hub. This return path bypasses the synth and has no software echo. A controller can expose an output endpoint without making any sound. There is no automatic routing to every instrument on the hub. Disable any unwanted MIDI thru in the PC application. Board Live shows the bridge mode, presence of a writable endpoint and any queue overflow.

## Architecture and replay

In the earlier native-host fixtures the native USB controller hosts the hub. PIO0 SM0–2, DMA0 and GP12/13 provide the CDC and optional MIDI device interfaces following R177. GP16 and PIO1 drive the LED. The system clock is 144 MHz. Core 0 services both USB ports. Core 1 runs the linked Firmware Designer Q15 rack and, if selected, the existing Standard APC1 program as a separate controller feeding the APC MIDI input. The rack consumes 32-frame blocks. A four-packet queue carries 48-frame stereo packets. The PC monitor drops packets when busy. Its audio never drives the host clock.

### Memory and replacement

The wizard and Firmware Designer both compile the rack and selected APC1 sources from usb/project.json into one program. The browser uses its WebAssembly exports. The performance UF2 uses the same C++ linked for Cortex-M33. The rack and APC communicate through MIDI and have separate state. The browser can still open the standalone APC instrument. In the performance firmware, replacing the linked group changes both entry points together.

The build follows the shared module memory and native group decisions in configurator ADRs 0023 and 0029. **Memory → Modules KiB** and **Module slot** set the P0 pool and the 1 or 2 KiB unit. **Build → First slot** places the linked group. The module reservation includes code, constants, initial data, alignment and replacement records. The linker separates zero-initialized state and rings. **Buffers KiB** reserves track space. Addressed MIDI uses full velocity arrays, so the linked ring sizes can exceed the planner's initial 64-byte cell estimates. Build shows the final numbers. The time shown by the planner estimates the rack alone. The extra controller and USB load need measurement.

| Full Steps allocation | Reserved bytes | Use |
|---|---:|---|
| Modules | 131,072 | 29,288 B package including 168 relocation sites, 15 slots occupied |
| Buffers | 204,800 | 21,504 B of active rings, 14 tracks with 16 buffers each |
| State | 80,952 | Linked working state including APC1 |
| USB and runtime | 90,112 | Driver data, frames, stacks, heap, queues and alignment allowance |
| Other | 0 | Editable reservation |
| Remaining | 25,544 | Outside the reservations above |

The single boot record at flash offset 0x20000 contains the MM2S group and cable and program bindings. Its last 56 group bytes hold the module budget, unit, buffer budget, other budget, zero-fill lengths, controller entry, reserved word and MM2 trailer. Each correction site is a 32-bit offset. The loader validates the CRC, sizes, aligned slot run, entry points and ordered absolute references before copying the program and zeroing the workspace. It maps code references into the chosen run and state and ring references after the module pool. Build checks the linked runtime leaves at least 8 KiB for the SDK heap below the core 0 stack. The original MM2G USB serial receiver handles its older format separately. It can restart in BOOTSEL for this install. It cannot run MM2S as a serial RAM test.

The high nibble of binding byte 10 selects CDC alone (0), direct MIDI (1) or window notes (2). The low nibble remains the audio output count. Core 0 loads and validates the binding before USB enumeration. Core 1 publishes MIDI into a bounded 256-event queue without waiting for the PC. A stalled queue triggers note and sustain release on the affected channels after service resumes. The return path retries a busy endpoint and discards any pending retry on removal. MMR1 status byte 6 carries the mode in bits 3–4, a writable hub port in bit 5 and a sticky overrun in bit 6.

MMR1 uses a CDC byte stream. PC to board messages carry 0xF5, bus, MIDI status and two data bytes. Buses 0–1 feed APC1, 2 feeds MPK, 3 feeds Tracks and 4 feeds generic keys, 5 feeds MicroFreak and 6 feeds pads. Buses 11 and 12 configure the USB interface cable and rack input. Bus 13 with status 0xFE maintains the session, 14 releases virtual input and 15 resets the performance. Label 127 carries a rotating interface description for Board Live. Each 128-byte return packet contains the MMR1 magic, sequence, capability flags, USB status, label address, eight rotating panel bytes, a sixteen-byte caption and 48 signed little-endian mono samples. The browser decodes the available controls. An existing MM2 diagnostic or unrelated CDC image needs a compatible runtime to use this page.

From the repository root, set PICO_SDK_PATH, PICO_TINYUSB_PATH (the APC host revision dae3f9a366bfcddbf9dcf1b48d7500286a849539) and R163_ARCHIVE (the pinned R177 base inputs/rp/dependencies.tar.gz). Build with the Pico SDK, Arm GCC, CMake and Ninja. Serve the synchronized configurator and APC web trees on ports 8115 and 8103. Use Node 22, Playwright Chromium and Python 3 with Unicorn 2.

```sh
lab=labs/hardware-design/ws34641
out=$(mktemp -d)
bash "$lab/build.sh" "$out"
cmp "$out/mpk_host.uf2" labs/apc-emulator/web/standard/designer/ws34641-host.uf2
node "$lab/memory.mjs"
CHECK_PLACEMENT=1 node "$lab/export.cjs" "$lab" "$out"
node "$lab/install.mjs"
for name in Live Steps Steps-M68; do
  python3 "$lab/replay.py" "$out" "$out/WS34641-$name.uf2" "$out/$name.pcm"
done
cmp "$out/Steps.pcm" "$out/Steps-M68.pcm"
node labs/hardware-design/registers-browser.cjs
node "$lab/from-scratch.cjs"
PIANO_OUT="$out/Direct" node "$lab/from-scratch.cjs"
NO_BRIDGE=1 PIANO_OUT="$out/Off" node "$lab/from-scratch.cjs"
WS_PIO_HOST=ON bash "$lab/build.sh" "$out/pio-host"
python3 "$lab/replay.py" "$out/pio-host" "$out/Direct.uf2" "$out/Direct.pcm" --live-steps
python3 "$lab/replay.py" "$out/pio-host" "$out/Off.uf2" "$out/Off.pcm"
node "$lab/browser.cjs" "$out/Direct.pcm" "$out/monitor.png"
```

The optional project.mjs conversion takes the original 16-node build 33 YAML with its saved buffer choices and an output directory. It assumes the node IDs of this specific fixture. Use the checked-in projects as the baseline for edits. The host template is built by build.sh. The serial template is the 2 MiB receiver from labs/apc-emulator/tests/usb-waveshare.mjs. Ship both templates and usb/project.json with the designer and Board Live assets. Rebuild stage-standard.mjs with labs/hardware-design/bundle-stage.mjs after changing shared audio or panel code.

### Software checks · 1 January 2027

| Image | Rack group | Browser CRC for 750 blocks | UF2 file |
|---|---:|---|---:|
| Live | 28,576 B | a57ad725 | 171,520 B |
| Steps | 29,288 B | 5b590cbe | 172,544 B |

The full wizard selection and Firmware Designer produced identical UF2 bytes. Both saved projects also rebuilt byte for byte. The Cortex-M33 replay used the existing captured speaker descriptor and simulated SDK calls. It rejected a damaged CRC and seven malformed records with recomputed CRCs. It exercised the CDC parser, MPK split, concurrent virtual inputs, APC register change, effect control, startup silence and panic. The card and monitor samples matched over 52,128 frames per image. Moving Steps to slot 68 with 1 KiB units and 32 buffers per track gave the same monitor stream. The separate packaging test exercised correction sites beyond byte 65,535. The browser replay checked fragmented serial input, nonzero Web Audio, returned pad labels, virtual tabs, four widths and disconnect. The installer used simulated idle and busy receivers and volume handles only.

The direct 108 BPM build uses APC Key 25 mk2, MPK mini mk3 with Kit, Circuit Tracks, 19 programs in two registers, Steps, MIDI filter and Drive, Echo and Room. Wizard and Firmware Designer both generated 182,272 bytes with 26,184 bytes outside the reservations. Its 610 µs rack estimate leaves 56.7 µs before controller and USB work. Removing Bridge MIDI produced a CDC-only image of 181,248 bytes. The emulated direct build matched 277,056 audio frames, preserved channel 10, rejected channel 2 on the MPK split, forwarded clock once and retained the physical key through virtual disconnect. Replay also checked PC output without a serial session, endpoint backpressure, removal, reconnection, pedal release and absence of software echo. The USB stack calls at the transfer boundary are simulated. Test enumeration on the target OS, simultaneous traffic, note releases and sustained timing on hardware before performance use.

In the direct rack, a 60 ms FM bell note in Overdub started again after 4,444.7 ms. In Live, the compiled WebAssembly rack produced a nonzero attack and release followed by silence through two complete cycles. The emulated Cortex-M33 image stayed silent for 4,500 ms following the release window. Both checks ran without a transport reset between note-off and the end of the observation.
