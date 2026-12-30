# APC Live and the rack catalogue

[Play in the browser](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/) · [Edit C++](https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/?instrument=apc) · [Firmware Designer](https://ai.dweomyr.it/minimidi/apc-emulator/standard/planner.html?plan=build) · [Module measurements](https://ai.dweomyr.it/minimidi/apc-emulator/standard/inventory.html#catalogue?view=measured)

R590 · 30 December 2026 · primary main at `a88575ccc8bf703d697ac8d6fb3fd49226d900fa` plus the R590 changes. This handoff supersedes the [R589 device handback](designer.md). The [R588 study](catalogue.md) remains a historical record.

## Kit and Drums as rack instruments · R594

[Play on APC](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/?mode=web) · [Firmware Designer](https://ai.dweomyr.it/minimidi/apc-emulator/standard/planner.html?plan=build&module=sound.kit) · [Kit source](https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/?module=sound.kit) · [Drums source](https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/?module=sound.drums) · [Waveshare standalone UF2](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/apc-standalone-waveshare-rp2350-usb-c.uf2) · [Controller guide](../../../labs/apc-emulator/usb-host/README.md#play-drums-on-the-keys)

30 December 2026, primary main `55c44a71` plus R594. Each instrument is a separate editable C++ generator with the usual notes, level, audio and MIDI through ports. Each can be linked into a rack or loaded as a movable MM2 group. The [catalogue](../../../labs/apc-emulator/web/standard/rack-kernel.js) owns the synthesis code. The APC project builder imports the same classes and shares the Q15 sine table. The controller routes note events and CC64, maintains register polyphony and calls the voice methods directly. USB Device loads the APC group. Standalone USB Host links the instrument code at build time. It can select either register without a computer. Replacing the standalone code requires a new image.

The [120-module archive](https://ai.dweomyr.it/minimidi/apc-emulator/standard/designer/miniMIDI-120.zip) includes the module and connected rack projects. Timing cells for the two revised instruments are blank until measured on physical boards. Each isolated group occupies two 2 KiB slots.

| Instrument | RP2040 group | RP2350 group | Isolated output CRC | Connected output CRC |
| --- | ---: | ---: | --- | --- |
| `sound.kit` | 2,852 B | 2,370 B | `df7eb6ff` | `513a0e51` |
| `sound.drums` | 2,868 B | 2,390 B | `26fc433c` | `89e6826a` |

### Replaying the release

Run these checks in `labs/apc-emulator`. The [standalone build instructions](../../../labs/apc-emulator/usb-host/README.md#sources) also work from the [downloadable APC archive](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/miniMIDI-APC.zip).

- `node tests/usb-kit.mjs` compares the first 512 samples of every key from 36 to 99 for both instruments in isolation, in a connected graph and through Play A/B. The outputs matched exactly after slot gain (92/128). `node tests/native-catalogue.mjs --emulate sound.kit sound.drums` replayed the same groups on native C++, WebAssembly and two Arm instruction models after relocation. The archive check replayed all 480 module and rack UF2 images for 750 blocks each.
- `node tests/usb-replay.mjs` exercises 472 packets, including sustain, retrigger, natural decay, Panic and switching views mid-hit. The stock RP2040, RP2350 and Waveshare bridge groups matched the WASM MIDI, LED and PCM bytes in emulation. The standalone M33 replay matched both channels over 241,664 frames at 48 kHz and 5,035 simulated USB transfers. A second hosted browser trace matched over 76,288 frames. Rebuilding the three USB Host images from the source ZIP reproduced all three downloads exactly.
- `node tests/usb-browser.cjs`, `node tests/usb-touch.cjs`, `node tests/usb-designer.cjs` and `node tests/standard-module-report.cjs` covered the served pages. Chromium exercised 320, 390 and 1280 px layouts, virtual MIDI and key labels. Holding Sustain on the phone surface kept a brief crash audible after release. The compiled APC preview showed the kit and the Designer regenerated both stock Device images byte for byte.
- The Waveshare RP2350-USB-C 34641 standalone UF2 is 300,544 bytes, SHA-256 `1eb9328a3e46eb5042d017ef5ffc0bfbd719a983df44f67d180e432dedd12cc6`. The workbench on 8103 served matching downloads. External URLs lead through Labs authentication. This was an offline round. The next physical check is to repeat the keyboard and CC64 gestures with the mk2 and a supported USB audio interface, and remeasure the two revised instruments.

## First key timing in APC Live · R593

[Play on the web](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/?mode=web) · [Touch replay](../../../labs/apc-emulator/tests/usb-touch.cjs) · [Player guide](../../../labs/apc-emulator/usb-host/README.md#play-the-instrument)

30 December 2026, primary main `1dbc7dd8` plus R593. The workbench on port 8103 and the downloadable source archive now share the updated browser scheduler. The C++ instrument, its 20,289-byte WebAssembly file and all board images are unchanged. The stock web player fetches and instantiates the instrument once. A key generates a MIDI event on pointer down. The resident instrument consumes the command, updates active voices and renders sixteen 32-frame blocks for a 512-frame packet at 48 kHz. A packet represents 10.67 ms of sound.

Before the fix, the page compared a deadline based on page time with the new audio clock before checking its validity. One late Enable sound trace requested a 524 ms timer. A separate warm playback trace in mobile Chromium showed a first touch reaching MIDI in under 1 ms, then waiting about 102 ms for a timer and 18 ms for scheduled playback. Overlapping touches waited only a few milliseconds for processing. The first touch caused an 86–89 ms gap in the scheduled audio in the virtual output test. Holding two keys caused no extra fetch or WebAssembly initialization.

The player discards deadlines on clock changes, starts work on input and refills on Web Audio block completion even during silence. It limits work per refill and serializes USB transactions. A short press and its release occupy separate packets. The held key count alone no longer triggers a redraw of all 40 pads. Open **Controls, routing & timing** to compare the latest first key with an added key. The meter starts at MIDI receipt and ends at the scheduled block boundary.

Run `node tests/usb-touch.cjs`, `node tests/usb-browser.cjs` and `node tests/usb-replay.mjs` from `labs/apc-emulator`. In the hosted touch run, Chromium with a Pixel 5 viewport and a virtual audio output scheduled four initial notes in 29, 24, 24 and 23 ms and three overlapping notes in 19, 24 and 20 ms. The last pair included an injected 450 ms deferral of page timers. After audio context resume the first key took 24 ms. A separate trace at fourfold CPU throttling showed no gaps between scheduled blocks. The extracted archive passed the touch replay. Web MIDI, simulated USB, downloads, the A/B pages, brief taps and release passed. Browser checks covered 1280, 390 and 320 px, plus 247 reference packets and 149 captured packets.

These values measure software scheduling. Audio output startup is separate. The lab's default headless audio backend sometimes held the audio clock at its first quantum for about two seconds. The timing test isolates that backend with Chromium's virtual output. No physical phone, Bluetooth path or speaker latency was measured. For field replay compare the two rows after a pause on the phone speaker and the chosen external output.

## Standalone Waveshare and independent browser player · R592

[Download standalone USB Host firmware](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/apc-standalone-waveshare-rp2350-usb-c.uf2) · [Play using Web MIDI](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/?mode=web) · [Sources](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/miniMIDI-APC.zip) · [Wiring, indicators and replay](../../../labs/apc-emulator/usb-host/README.md#standalone-instrument)

30 December 2026, primary main `e825a6fd` plus R592. The standalone image boots from flash on the Waveshare RP2350-USB-C 34641. Core 0 hosts the APC Key 25 mk2 and full-speed UAC1 output through the red hub. Core 1 runs the instrument and sequencer. The native port is beside the buttons. The opposite connector supplies power only. Follow the [R184 setup](../../../labs/stack-boot/r184/README.md#set-up-and-play) for a single supply. The image uses the onboard status LED, the R177 board layout and the R163 captured descriptors for replay. It needs no PC, serial session, SD card or PSRAM. Session saves use RAM. The R591 bridge and the two stock Pico targets are unchanged.

The release UF2 occupies 294,912 bytes with SHA-256 `2cce95a3b101b9bee7b8882d9f5f6260732d04a30281396084cf79caa9f39ad2`. Linked size is 147,020 bytes with 244,636 bytes of BSS including the 16 KiB music stack. All three USB Host targets rebuilt from the extracted archive and the Waveshare UF2 matched byte for byte. The host panel tests passed under address and undefined behavior sanitizers.

The Cortex-M33 replay used the release UF2, simulated USB calls and inter-core queues. Both output channels matched the WebAssembly reference over 126,464 frames across 247 packets, all 64 programs and eight Play B functions. This produced 2,635 stereo transfers and 493 APC lamp messages. A second replay of 151 packets from the hosted simulator matched for 77,312 more frames. Checks cover card removal, controller feedback without a card, a busy endpoint, a stale transfer callback and silence after disconnecting the controller while holding a note.

The workbench on port 8103 served matching downloads and assets. Chromium exercised both USB roles and the web-only page at 1280, 390 and 320 px. Simulated Web MIDI drove sound, panel events and lights with zero serial traffic in web mode. The external URLs redirect to Labs authentication. No physical hardware was used. Next check a cold boot on the red hub with the mk2 and the captured USB audio card, then hold a chord and remove one register. Listen for continuity under panel activity and check the LED for late packets. USB negotiation, real-time margins and acoustic output remain unmeasured.

## Waveshare RP2350-USB-C · R591

[Waveshare UF2](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/apc-live-waveshare-rp2350-usb-c.uf2) · [APC Live](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/) · [Connections and rebuild](../../../labs/apc-emulator/usb-host/README.md#waveshare-rp2350-usb-c)

The 30 December 2026 follow-up uses the R590 instrument at `63f9c22e` with a dedicated receiver for [SKU 34641](https://docs.waveshare.com/RP2350-USB-C). The RP2350A and 2 MiB flash settings follow [R177](../../../labs/stack-boot/r177/adapt.py). Native USB enumerates as `miniMIDI APC WS34641` in the descriptors. The browser connects to the APC separately. PIO USB and the board RGB pin are unused.

Pico SDK 2.1.1 built a 26,884-byte receiver. The 164,352-byte UF2 ends at flash offset 120,320 (exclusive). SHA-256 `89de718212bfaa0061c7c36e1954ce11a729151abc5b2d840f6cc01a9d513072`. Picotool identified the RP2350 Arm target and board. The extracted instrument ran in Cortex-M33 emulation. The 750-block preview returned `6a7794f7`. All 247 reference packets and 146 packets captured from the hosted browser simulator matched WebAssembly for PCM, LEDs and MIDI. The browser test checked the actual download and exercised the pages at 1280, 390 and 320 px with simulated serial and MIDI ports. No physical Waveshare or APC was connected in this round. The timing measurements below belong to R590.

## What to try

Start with **Enable sound → Hold chord** on Play A. Turn off Felt. FM bell continues from its current phase. Turn off FM bell and the chord goes silent. Turn either register back on while the keys are held. One note consumes one place in the slot's polyphony before fan-out to the enabled registers. There are 16 slots, 16 registers per slot, four MIDI and four audio inserts per slot, and a shared pool of 48 synthesis voices. Reaching the voice limit raises a notice. A slot with no enabled registers is silent.

Switch to **Play B** with scene 4. The bottom row selects MIDI input, MIDI output, MIDI inserts, audio input, audio output, audio inserts, voices or TDM. **Assign** maps the 64 built-in synthesis programs and eight external MIDI destinations to registers. The programs use four synthesis algorithms. The sample importers and Circuit tools remain separate [Firmware Designer inputs](designer.md). The TDM page enforces one writer per channel and routes inside this instrument. External clocks and wire transfers require the physical transport.

**Steps** edits 32 steps, five patterns per slot, four notes with velocity per step. Press Steps again to see eight slots by four steps. The bottom row selects a beat while stopped. Playback follows the applied step. The held target stays fixed during a change of beat. Encoder 8 controls tempo. **MIDI** provides a source matrix and direct routes. **Audio** provides eight mono buses, returns and inserts. **System** chooses a monitor bus, tempo, mutes and Follow. **Files** provides preset sets, three built-in assignment palettes and explicit session save and recall for eight racks and eight songs. Each saved song holds 128 note events. A larger save fails before replacing the old one. Unplugging or restarting clears the session. This USB-only instrument does not mount a card.

Open **Firmware Designer → Open APC instrument** and build either target. **Play build on APC** sends the compiled Q15 WebAssembly to a fresh simulator tab over a short-lived same-origin channel. The native C++ editor offers the same action after building. One browser test changed the starting registers from Felt and FM bell to Felt alone and verified that the new tab ran the edited binary. Compiling the stock project through the hosted UI produced both downloadable UF2s byte for byte.

## Two USB roles

See the [source archive guide](../../../labs/apc-emulator/usb-host/README.md) for BOOTSEL, both USB connection options and isolated builds. Installing a UF2 replaces the previous firmware. Both images start quietly.

- **Device** uses the existing MM2 loader. The full instrument is a replaceable C++ module. The simulator and the physical boards receive the same input packets. A desktop browser mediates the two USB cables, sends changes to the mk2 LEDs and plays the mono digital stream. The browser Web MIDI driver uses separate key and panel ports. No GPIO audio hardware is needed.
- **Host** runs Standard A and B plus the earlier [Classic panel](../../../labs/apc-emulator/performance/README.md). Hold Shift and press Stop All to change panels. The native port is occupied by the controller or hub. The host can route MIDI registers to another USB MIDI instrument. No audio is sent to the APC. Host variants build for both stock boards. The actual USB host connection was unavailable for this run.

### Interface

`web/standard/usb/player.cpp` exports an MM2 entry and accepts a panel identification command. The device accepts `panel` on an idle installed APC image. Each `tick` has zero to sixty four-byte events (port, status, note or CC, value). The reply contains `APC1`, a 32-bit little-endian peak processing time in µs, three 128-byte planes for lights, destinations and velocities, then 512 signed PCM16 samples. Sixteen 32-frame calls at 48 kHz make one 1,416-byte reply. `quiet`, disconnect or two seconds of inactivity stops the session. The hardware transport is serial over USB. Browser playback determines the listening latency. No USB Audio class driver is needed for this stream.

## Bench and browser evidence

The [120 modules](https://ai.dweomyr.it/minimidi/apc-emulator/standard/designer/miniMIDI-120.zip) comprise 64 programs, 34 processing kernels, 14 adapters and eight endpoint windows. The endpoint windows deliberately hand off data to platform drivers. The six previously reduced implementations now cover velocity sequencing, note priority and restoration, a two-input mixer, threshold and spectral analysis, interpolated echo and a damped reverb network. Drive and OLED rendering were also extended. Different state lengths contribute to the linked rack and its replaceable alternatives. Independent processors can load independent copies.

| R590 observation | Charlie · YD-RP2040 | Alpha · WeAct RP2350B |
|---|---:|---:|
| Isolated entries, 750 blocks each | 120 | 120 |
| Linked test racks, 750 blocks each | 120 | 120 |
| Highest observed isolated block, µs | 313 | 83 |
| Highest observed linked block, µs | 285 | 170 |
| Late blocks across the catalogue runs | 0 / 180,000 | 0 / 180,000 |
| APC linked group, bytes | 55,452 | 54,608 |
| APC group allocation, 2 KiB slots | 28 | 27 |
| APC preview, CRC32 over 750 blocks | `6a7794f7` | `6a7794f7` |
| APC 247-packet replay peak, µs per block | 402 | 204 |
| Sustained chord, ms for 1,578.7 ms of PCM including transport | 733.9 | 443.9 |
| Hosted simulator packets compared live | 170 | 167 |
| Hosted simulator highest block, µs | 327 | 173 |
| Stock USB Device UF2, bytes | 166,400 | 163,840 |
| Separate USB Host build BSS, bytes | 226,772 | 226,384 |

The fixed trace covers all 64 programs, all eight B functions, MIDI through, held notes, sustain, bus toggles, TDM writer conflict, recording, knob control and slot selection. For the live test, Playwright drove the existing APC Key 25 simulator at 1,280 and 390 pixels. A private pipe supplied the serial adapter with real replies from the assigned boards. The runner checked every PCM sample, LED, status byte, destination and velocity against the in-page WebAssembly. Device discovery, the browser serial permission picker and Web MIDI ports were simulated. The deployed player opens the user-selected ports with the browser APIs. No hardware controls were served over HTTP. Timing includes measured DSP observations only where stated. These are finite workloads, with no bound on arbitrary racks or host latency.

The 480 packaged UF2 variants also passed relocation, boot and 750-block checks under Arm emulation. The physical catalogue runs loaded the corresponding movable groups in RAM. The physical **installed** images for the APC tests were built for `r9_weact` and `pico`. Both stock host UF2s rebuilt byte-identically from the downloaded archive. A native sanitizer test exercised the host panel switch, classic pages, MIDI register routing, LED packet generation, held step editing, velocity retention, 4 → 5, 8 → 9 and loop wrap, session recall and disconnect.

The hosted tests covered 320, 390 and 1,280 pixels, the CPU planner, editor, source and binary downloads, error cases, lab return, simulated MIDI disconnect, the older Standard instrument and both the hosted and offline Classic pages. The authenticated origin on port 8103 served matching files over the container network. The public route returned the expected Cloudflare Access redirect. The simulated audio stream was checked digitally. No physical APC, external TDM, analogue output, OLED, SD, acoustic capture or mobile device USB test was performed. The earlier real-media study was not repeated for this update.

## Reproduce

Use the primary checkout with Node 22, Playwright Chromium, native C++20, the Pico SDK, Arm GCC, CMake, Ninja, Python, Unicorn and XlsxWriter. The full repository includes the catalogue and browser compiler. The [APC archive](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/miniMIDI-APC.zip) also works independently for simulator playback and USB Host builds.

```sh
export FW_RESULTS="$(mktemp -d)"
configurator/native-loader/build-designer.sh "$FW_RESULTS/fw"
cmake -S configurator/native-loader -G Ninja -B "$FW_RESULTS/fw/r9_weact" \
  -DPICO_BOARD=r9_weact -DMM_RAM=OFF -DMM_DESIGNER=ON -DCMAKE_BUILD_TYPE=Release
cmake --build "$FW_RESULTS/fw/r9_weact"
cd labs/apc-emulator
node tests/standard-kernels.mjs --guide --write-sizes
node tests/native-catalogue.mjs
node tests/usb-effects.mjs
node tests/usb-build.mjs
node tests/designer-images.mjs APC
node tests/usb-replay.mjs
node tests/usb-browser.cjs
node tests/usb-designer.cjs
node tests/standard-module-report.cjs
python3 tests/usb-workbook.py
```

For host builds set `PICO_TINYUSB_PATH` to the MIDI host revision in the source guide and run `bash usb-host/build.sh` then `python3 tests/usb-sources.py`. Keep the Pico SDK bundled TinyUSB for the Device build.

Only an assigned operator may repeat the [bench procedure](../../../labs/environment/BENCH.md) under a fresh active ledger claim. Follow the [catalogue replay order](designer.md). Prepare `checked.jsonl` and `linked.jsonl` in the private results directory, run `node tests/usb-report.mjs` then `REPLAY_MODULES_ONLY=1 python3 tests/designer-report.py` and regenerate the kit. For the installed instrument use `node tests/usb-replay.mjs ROUND CLAIM` followed by `node tests/usb-browser.cjs ROUND CLAIM` on the loopback workbench. Keep all private captures outside the site and repository.

## Handoff

Alpha and Charlie were left in the installed APC Device player, silent and idle. Both replied to `id` with installed 1 and live 0. Use the existing serial `bootsel` update or BOOTSEL. Probe Hub reported slot 0, no queued or pending work, disabled bridges and zero output-enable and pull masks. Probe firmware, Bravo, Delta, Delta's P3 updater and the external host and audio pins were untouched. The next physical validation needs a powered APC Key 25 mk2 to check real key and panel enumeration, LED brightness and reconnect in the two USB roles.

## R595 · Rack editing and source access

Browser only, tested on primary main f077e953 plus R595. In Design, Library opens the catalogue for this editor. Add to rack sends a module ID to the open editor in the same browser and origin. A separately opened catalogue asks which editor to use when several respond. The editor compiles the change and keeps undo history. New rack starts separately. Select a node and use C++ in the inspector to open its source in another tab.

Use + Module to search by name or signal. Select two ports in either order. Highlighting indicates signal type, with graph constraints checked on commit. Replay with node tests/rack-graph.cjs, node tests/standard-editor.cjs and node tests/standard-module-report.cjs from labs/apc-emulator. Chromium covered 390 and 1280 px editing and catalogue layout down to 320 px. Replayed rack-graph against the deployed APC service on 8103. No physical phone, Pico or firmware changes.
