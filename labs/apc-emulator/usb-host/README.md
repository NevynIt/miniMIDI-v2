# miniMIDI APC Live

[Standalone Waveshare UF2](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/apc-standalone-waveshare-rp2350-usb-c.uf2) · [APC in the browser](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/?mode=web) · [Source archive](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/miniMIDI-APC.zip)

[Online simulator](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/) · [Firmware Designer](https://ai.dweomyr.it/minimidi/apc-emulator/standard/planner.html?plan=build) · [C++ project editor](https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/?instrument=apc)

## Play the instrument

For the browser alone, connect the APC Key 25 mk2 to the computer and open [APC in the browser](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/?mode=web) in desktop Chrome or Edge. Choose **Connect APC**, allow MIDI access and choose **Enable sound**. Use port 1 for keys and port 2 for the panel and lights if prompted. The WebAssembly instrument runs locally and plays through the computer. The Waveshare can stay unplugged.

For local playback, run this command from the extracted archive and open [APC Live](http://127.0.0.1:8103/standard/usb/). The archive includes the simulator. The editor, designer, Classic browser page and lab navigation use the full online site.

```sh
python3 -m http.server 8103 --bind 127.0.0.1 --directory labs/apc-emulator/web
```

Choose **Enable sound → Hold chord** and turn off one register in row 2. Try Play B and select a function on the last row. Press Steps twice for the eight-column overview. Scene buttons A–E select patterns in the 32-step view. Files saves up to eight racks and eight songs in volatile memory. Each song memory holds up to 128 events. Reloading the page or reconnecting clears them.

For touch timing, play a key, hold it and add another. Open **Controls, routing & timing → Key timing**. The first and added key rows report the latest MIDI input wait, rendering time and queue ahead of the scheduled Web Audio block in milliseconds. In USB Device mode the middle column includes the serial round trip. Actual speaker, headphone or Bluetooth playback can add latency. In the browser player the WebAssembly instrument loads once per session and stays in memory between notes.

With the local server running, use Node 22 with Playwright and its Chromium browser to run `node labs/apc-emulator/tests/usb-touch.cjs` from the archive root. The test drives real browser touch events against a virtual audio output. It covers late sound enable, idle and overlapping notes, a 450 ms timer delay, a short tap and audio context resume.

### Play drums on the keys

Start on an empty slot such as **02**. On Play A, press pad 5 in row 3 (**Kit**). On Play B, select **Voices** in the bottom row, then the same pad. Other enabled registers will layer with the drums. To change the register to **Drums**, choose **Assign → Bank 2**, tap the register, then choose **Drums**. Return to Play.

| Key from middle C | C | C♯ | D | D♯ | E | F | F♯ | G |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| MIDI note | 60 | 61 | 62 | 63 | 64 | 65 | 66 | 67 |
| Instrument | Kick | Snare | Hat | Rim | Tom | Bell | Wood | Crash |

The layout follows the APC Classic kit. Each group of eight semitones changes tuning, with 64 different strikes across notes 36–99. The pattern wraps outside that range. Turn on **Show labels** for the current keys. The C++ instrument accounts for MIDI transposition and the virtual keyboard follows Octave −/+.

Release a key to stop its voice. Hold **Sustain** (CC64) to let brief hits decay. Strike the same key again for a new attack. Releasing Sustain stops the released keys. Changing views keeps a ringing hit intact.

[Kit](https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/?module=sound.kit) and [Drums](https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/?module=sound.drums) are separate, movable MM2 instruments. In [Firmware Designer](https://ai.dweomyr.it/minimidi/apc-emulator/standard/planner.html?plan=build&module=sound.kit) use **Add to rack** or **Open test rack**. Both accept notes and level and expose sound and MIDI through. The MIDI source supplies the note gates. Each instrument synthesizes its own tones and noise with a shared sine table in linked builds.

The APC build uses the same catalogue classes and calls their voice methods directly, so the APC can distribute its existing voice pool across registers. The USB Device project loads APC as a group. The standalone USB Host firmware links these voices into its image, as it does for the other instruments. Selecting a different instrument on APC changes the active register. Replacing compiled code on the standalone board requires rebuilding the UF2.

### Choose the USB role

The firmware files sit in `labs/apc-emulator/web/standard/usb`. Choose `pico` for RP2040 or `pico2` for RP2350. Installation replaces the current firmware. Hold BOOTSEL while connecting a stock board to the computer and copy one UF2 to its mounted drive. Repeat with another UF2 to change the USB role.

- **apc-live** uses USB Device. Connect the Pico to the computer. Choose **Connect Pico** in a desktop browser with Web Serial. When the display confirms the chip, every block and light comes from the Pico. The browser plays the mono stream and handles the simulated controller or a real APC through Web MIDI. With a physical APC Key 25 mk2 connected to the same computer, choose **Connect APC**. Select the key input on port 1 and both panel directions on port 2.
- **apc-host** uses the board's native connector as USB Host. Use a properly powered host setup for the mk2. Hold Shift and press Stop All to switch between Standard and Classic. Standard register 15 sends MIDI channel 1 to a second USB MIDI instrument through a hub. The controller has no speaker and the host build has no audio sink. Use the Device image to listen to the internal synthesis. Host checks covered software and both builds. A physical controller test is pending.

## Waveshare RP2350-USB-C

### Standalone instrument

[Download the standalone UF2](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/apc-standalone-waveshare-rp2350-usb-c.uf2) · [Board diagram](https://docs.waveshare.com/RP2350-USB-C#onboard-resources) · [Schematic](https://github.com/waveshareteam/RP2350-USB-C/blob/main/hardware/schematics/RP2350-USB-C.pdf)

1. Disconnect the hub and all power. Hold BOOT and connect native USB-C (6, next to the buttons) to the computer. Release BOOT. Copy `apc-standalone-waveshare-rp2350-usb-c.uf2` to the mounted drive. This replaces the installed firmware. Disconnect the computer after the drive disappears.
2. Connect the APC Key 25 mk2 and a compatible USB sound card to the red hub. Plug the hub into the native port. Connect headphones or speakers to the sound card. This setup relies on the red hub used with this board. A Type-C hub that requires host role negotiation may stay off.
3. Power the board through the opposite USB-C connector (9). The connectors share the supply. Use one suitable source for the board and peripherals and avoid hubs that feed power back to the board. GP12 and GP13 stay unused.
4. Play a chord. Turn off one of the two active registers and listen to the other. In Play, press scene 4 to switch A/B. Hold Shift and press Stop All for Classic. Files keeps saves in RAM until power off.

The board runs the instrument and hosts the controller without a computer. The USB audio output accepts full-speed UAC1 stereo 16-bit PCM at 48 kHz with adaptive or synchronous playback and no feedback endpoint. Standard sends its mono mix to both channels. Without a compatible card you can still use the panel, lights and external USB MIDI. Register 15 initially sends to channel 1 on a second MIDI instrument.

The onboard LED turns blue briefly on input and green when streaming. Two red pulses mean the controller is missing, three mean no supported audio output and four indicate a late frame or transfer problem. The release image was checked using a Cortex-M33 emulator with simulated USB peripherals. Physical playback on this setup remains to be checked.

### Optional USB Device bridge

[USB Device bridge UF2](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/apc-live-waveshare-rp2350-usb-c.uf2) · [APC Live](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/) · [Waveshare port diagram](https://docs.waveshare.com/RP2350-USB-C#onboard-resources)

This USB Device image targets SKU 34641. Hold BOOT while connecting the native programming port (6 in the diagram) to the computer with a data cable. Release BOOT and copy the UF2 onto the boot drive. Installing it replaces the previous firmware. Leave PIO-USB (9) empty. Connect the APC Key 25 mk2 to the computer separately. In APC Live select **Connect Pico → miniMIDI APC WS34641**, then **Connect APC → Enable sound**. Check that the engine reads **USB · RP2350**. Set keys to port 1, pads and lights to port 2. Try Hold chord before testing the physical keys.

To rebuild from the full repository, use the SDK with its bundled TinyUSB and Node 22. From `labs/apc-emulator` run `env -u PICO_TINYUSB_PATH FW_RESULTS=/tmp/apc-waveshare node tests/usb-waveshare.mjs`. The output is `web/standard/usb/apc-live-waveshare-rp2350-usb-c.uf2`. This compiles the project in this folder with the Firmware Designer toolchain and packs it with the 2 MiB Waveshare receiver.

## Sources

The C++ project in `project.json` contains the APC instrument, patches, lookup tables and module entry point. Import it in the online Firmware Designer with **C++ → Import C++ project**. Select a target, build and choose **Play build on APC** or **Download UF2**. The loader source is in `configurator/native-loader`. The host build also includes the earlier controller, patchbay and sequencer C++. Set `PICO_SDK_PATH` to the Pico SDK and `PICO_TINYUSB_PATH` to TinyUSB revision `dae3f9a366bfcddbf9dcf1b48d7500286a849539` with MIDI host support. Use CMake, Ninja and the Arm GCC toolchain.

```sh
cd labs/apc-emulator
for board in pico pico2; do
  cmake -S usb-host -B "build-$board" -G Ninja -DPICO_BOARD="$board" \
    -DPROJECT_HEADERS="$PWD/web/standard/usb" -DPICO_TINYUSB_PATH="$PICO_TINYUSB_PATH" -DCMAKE_BUILD_TYPE=Release
  cmake --build "build-$board"
done
```

To reproduce the standalone UF2 from the archive or repository, start in `labs/apc-emulator`. Use Pico SDK 2.1.1, the pinned TinyUSB above, Node 22, Python 3 with Unicorn 2, native g++ and Arm GCC. The script runs the controller tests with sanitizers and builds all three host images. The replay compares the linked Waveshare firmware against the C++ WebAssembly simulator using the captured mk2 and USB sound card descriptors.

```sh
export FW_RESULTS="$(mktemp -d)"
SOURCE_DATE_EPOCH=1797811200 bash usb-host/build.sh
APC_REFERENCE="$FW_RESULTS/trace.json" node tests/usb-replay.mjs
python3 usb-host/replay.py "$FW_RESULTS/host-waveshare_rp2350_usb_c" "$FW_RESULTS/trace.json"
```

In the full repository, run `node tests/usb-build.mjs` before rebuilding after any change to the editor sources or rack catalogue.
