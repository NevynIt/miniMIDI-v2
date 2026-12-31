# miniMIDI · 120 modules and connected rack tests

[Open Firmware Designer](https://ai.dweomyr.it/minimidi/apc-emulator/standard/planner.html?plan=build) · [Browse modules](https://ai.dweomyr.it/minimidi/apc-emulator/standard/inventory.html#catalogue?view=linked)

Start with `index.csv`. Choose a directory by module ID, for example `sound.flute`. Each folder contains a standalone test, a small rack with test inputs and connections, two C++ source trees, two native JSON projects and four USB test images. The shared MM2 headers are in `include/`. Native projects use the editor's runtime and compiler support.

- In Firmware Designer choose **Open project → rack.yaml**. Use **Design** for connections and controls. Select **Firmware → Build** to switch processors or listen in WebAssembly. **Compare racks** reads several projects with the current processor budgets.
- For C++ editing, import `module.json` or `rack.json` in the [native editor](https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/). The standalone project uses slot M5. The connected rack starts at M1.
- For a stock **Pico** use `*-rp2040.uf2`. For a stock **Pico 2** use `*-rp2350.uf2`. Choose `module-` for the isolated code or `rack-` for the connected graph. Installation replaces firmware. Hold BOOTSEL while connecting by USB and copy the matching image. Do not install these stock images on a system with a resident loader or a different board layout.
- The receiver powers up silent. Send `preview` from a USB serial terminal. Compare the CRC in the reply with the expected column in `index.csv`. The numbers after the CRC are total time in microseconds, peak time and late blocks. Send `bootsel` to re-enter the loader. Alternatively build the same project in the browser and choose **Check installed UF2** or **Capture from Pico**. Only run trusted code.
- `boards.csv` and `linked.csv` include 750-block checks at 48 kHz. R590 measured the original set on both chips. The revised Kit and Drums entries have blank timing cells pending another hardware run. An Arm emulator checks all 480 current UF2 files for target, layout, relocation and output against WebAssembly.
- [Kit](https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/?module=sound.kit) and [Drums](https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/?module=sound.drums) are ordinary instrument modules. Connect a MIDI source to notes and sound to an audio output. Starting at MIDI 60, eight keys play kick, snare, hat, rim, tom, bell, wood and crash. Each group of eight has its own tuning. The controller handles the sustain gate.
- These tests use digital audio and MIDI buffers. The TDM tests run in local loopback. Adapters use normalized events and prepare display data. Hardware drivers are separate. See the implementation column for each module's scope.
- For Circuit scenes use **Samples → Open sampler** and your own Pack. The Circuit directory contains the player and packing code for reference. Firmware Designer generates the media header from the selected project. No private assets are included.

For the combined Standard A/B instrument, open [APC Live](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/). The `apc` and `apcMk2` folders in this catalogue exercise individual surface adapters. The separate [APC package](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/miniMIDI-APC.zip) contains the playable instrument, controller simulator, firmware builds and sources.

R590 · 30 December 2026 · builds based on primary revision `a88575cc` plus the R590 changes.
