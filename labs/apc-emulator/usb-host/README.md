# miniMIDI APC Live

[Online simulator](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/) · [Firmware Designer](https://ai.dweomyr.it/minimidi/apc-emulator/standard/planner.html?plan=build) · [C++ project editor](https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/?instrument=apc)

## Play the instrument

For local playback, run this command from the extracted archive and open [APC Live](http://127.0.0.1:8103/standard/usb/). The archive includes the simulator. The editor, designer, Classic browser page and lab navigation use the full online site.

```sh
python3 -m http.server 8103 --bind 127.0.0.1 --directory labs/apc-emulator/web
```

Choose **Enable sound → Hold chord** and turn off one register in row 2. Try Play B and select a function on the last row. Press Steps twice for the eight-column overview. Scene buttons A–E select patterns in the 32-step view. Files saves up to eight racks and eight songs in volatile memory. Each song memory holds up to 128 events. Reloading the page or reconnecting clears them.

The firmware files sit in `labs/apc-emulator/web/standard/usb`. Choose `pico` for RP2040 or `pico2` for RP2350. Installation replaces the current firmware. Hold BOOTSEL while connecting a stock board to the computer and copy one UF2 to its mounted drive. Repeat with another UF2 to change the USB role.

- **apc-live** uses USB Device. Connect the Pico to the computer. Choose **Connect Pico** in a desktop browser with Web Serial. When the display confirms the chip, every block and light comes from the Pico. The browser plays the mono stream and handles the simulated controller or a real APC through Web MIDI. With a physical APC Key 25 mk2 connected to the same computer, choose **Connect APC**. Select the key input on port 1 and both panel directions on port 2.
- **apc-host** uses the board's native connector as USB Host. Use a properly powered host setup for the mk2. Hold Shift and press Stop All to switch between Standard and Classic. Standard register 15 sends MIDI channel 1 to a second USB MIDI instrument through a hub. The controller has no speaker and the host build has no audio sink. Use the Device image to listen to the internal synthesis. Host checks covered software and both builds. A physical controller test is pending.

## Waveshare RP2350-USB-C

[Download the Waveshare UF2](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/apc-live-waveshare-rp2350-usb-c.uf2) · [APC Live](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/) · [Waveshare port diagram](https://docs.waveshare.com/RP2350-USB-C#onboard-resources)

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

In the full repository use `bash usb-host/build.sh` with `FW_RESULTS` set to an empty build directory. This reads the shipped project headers and runs controller tests with sanitizers. Run `node tests/usb-build.mjs` before rebuilding after any change to the editor sources or rack catalogue.
