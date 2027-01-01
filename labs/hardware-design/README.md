# Hardware Design Lab

[Board finder on Labs](https://ai.dweomyr.it/minimidi/configurator/hardware-design/) · [Assignment](BRIEF.md) · [Design principles](../../docs/design-principles.md) · [Board research](../../docs/board-survey.md)

Hardware Designer hosts this guide through its [existing authenticated route](../../configurator/HOST.md). **Board guide** opens a new tab to preserve edits. The lab has no separate port.

## Guided setup

[Build from loose parts](BREADBOARD.md) covers 50 breadboard, perfboard and plug-in options, the Zero socket carriers, evidence and printable exports.

Open the [setup wizard](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html) or start with [Pico 2 and sequencer](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html?items=pico2-1&goals=synth,seq). The Board Finder also opens the wizard with selected products, quantities, assembly method and goals.

1. Pick musical goals and optional ports or controls. Each suggestion covers the requested features on paper. Read the hardware notes before buying. The estimate counts priced products once, with kit contents listed underneath. It excludes later edits, unpriced items and accessories.
2. Keep the generated hardware or review it in Hardware Designer. **Use in wizard** returns an edited portable copy to the originating tab. Changing the primary profile requires a fresh board selection. Changing goals or hardware regenerates the design.
3. Pick controllers, sound layers, effects, MIDI tools and tempo. A bridge sends the original notes to a MIDI output. The sequencer and MIDI tools precede the sound layers. The mixer combines those layers before the effects in selection order.
4. Run the generated rack in WebAssembly and try individual keys. Open the editable project in Firmware Designer or download YAML. The local test build uses the existing USB serial MM2 receiver on a stock Pico or Pico 2. A controller mapping can be exercised with synthetic notes while its physical USB connection, LEDs, audio hardware and distributed processing still require separate drivers or integration work.

The [wizard](../../configurator/web/hardware-design/wizard.mjs) uses the same product catalogue, matcher, hardware writer and reader as the finder. Add a product with its sourced routes and update the survey, product records and model tests together. The [compiler frame](../apc-emulator/web/standard/designer/wizard-engine.mjs) reads RackModel types and accepts compatible surface outputs, note-driven generators and single-input audio or MIDI effects. New port layouts need a wiring rule in that frame. Both paths use the existing BlockPlan and Firmware Designer compiler. On unsupported processors only the musical rack transfers, using a labelled RP2350 reference for simulation. Keep the hardware YAML separately.

## From an idea to a rack

Try [Pocket sequencer](https://ai.dweomyr.it/minimidi/configurator/hardware-design/?build=hat), [Wired TDM](https://ai.dweomyr.it/minimidi/configurator/hardware-design/?build=tdm) or [Ten modules](https://ai.dweomyr.it/minimidi/configurator/hardware-design/?build=bank). Choose features, add up to two product types, then choose a quantity for small modules. Perfboard and carrier options record an assembly preference. Subtotals omit unpriced items. A sensor alone needs a controller.

The [matcher](../../configurator/web/hardware-design/match.mjs) intersects requested features, offers complementary pairs and lists gaps. Features include software opportunities. USB audio to an external DAC requires host service. USB audio to a computer requires device service. A hub does not add a second computer-facing connection. A pair can cover a wish list while its interconnect is still unassigned.

The [exporter](../../configurator/web/hardware-design/design.mjs) loads the current standard library, adds embedded commercial profiles and calls the existing portable snapshot writer. The same bytes feed the download and either editor. The sender checks the child window, origin and random token. Only the token enters the URL. The new Hardware Designer tab runs the normal file reader and opens the GPIO inventory. The original project stays in its own tab.

Physical components, signals, locks, USB assignments and processor identities live in the regular model. The snapshot includes the relevant GPIO subset for each processor. A profile can omit unrelated signals. The original choices and open work in `extensions.boardGuide` are historical notes. Editing the connections in Hardware Designer updates the real model independently. A lock records the documented wiring assumption. The operator must still confirm fit and function. User additions to the standard library are unnecessary.

The firmware reader recomputes the snapshot and propagates review findings. The saved firmware project retains the full hardware YAML. Firmware Designer currently needs an RP2040 or RP2350 primary. Processor family matches provide planning budgets only. The local browser rack and the native test image do not implement distributed playback or all peripheral drivers. Use the actual target definition and flash layout before considering an image. ESP32, Nordic, Teensy and Linux profiles are useful in Hardware Designer.

The existing [R9](../../configurator/web/designs/wired-r9.yaml) and [breadboard](../../firmware/breadboard-builds.md#tdm-and-memory) TDM maps are the only automatic pair assignments. The primary checkout's configurator ADRs 0008, 0017–0021 and 0024–0026 separate physical wiring, firmware allocation and rack placement. See the [transport contract](../../docs/firmware-research/08-tdm-peer-transport.md) for shared and segmented systems. Do not extrapolate R9 writer roles to XIAO or Zero banks. No selection drives a device or grants a slot.

## Build and replay

Use Python Markdown 3.11.5, Node 22 and Playwright Chromium. From the repository root run

```sh
python3 labs/hardware-design/publish.py
node labs/hardware-design/guide-check.mjs
(cd configurator && node --test tests/*.test.mjs)
DESIGNER_ORIGIN=http://127.0.0.1:8115 node labs/hardware-design/guide-browser.cjs
DESIGNER_ORIGIN=http://127.0.0.1:8115 node labs/hardware-design/wizard-browser.cjs
```

Update product records in [publish.py](publish.py) along with the survey. The script refreshes HTML, CSV and the catalogue module from the English documents and [template](research.html). Serve the complete [web directory](../../configurator/web/) with its library and references. The browser test uses the two running lab origins on 8115 and 8103. Set the first URL to the host's lab interface when loopback is unavailable.

If processor IDs change, regenerate the Firmware Designer reader with the same model. The primary checkout supplies the existing reader entry point and build script. On this branch, using esbuild 0.28.2, the equivalent command from the repository root is

```sh
(cd configurator && esbuild --sourcefile=firmware-reader.mjs --bundle --platform=browser \
  --format=esm --external:node:* --minify \
  --outfile=../labs/apc-emulator/web/standard/designer/hardware.js \
  < /workspace/miniMIDI-v2/configurator/firmware-reader.mjs)
```

Deploy the guide directory, the Hardware Designer entry link and receiver in app.mjs, its hardware model and the corresponding Firmware Designer bundle together. Include designer/wizard-engine.html, wizard-engine.mjs and workshop.js in the APC service. Preserve the existing primary checkout's Firmware Designer button and handler. The 8103 service serves the APC lab checkout. Compare its served bundle to the generated file. An older reader can refuse a valid new board as a stale snapshot.

## Replay record · 1 January 2027

- 45 commercial entries and 27 selectable features. The [model replay](guide-check.mjs) passed 895 cases including single boards, supported combinations, repeated modules, GPIO assertions and rejection of altered processor data.
- The [browser replay](guide-browser.cjs) passed at 320, 390, 768 and 1280 pixels on the live service origins. It checked the ESP32-S3 GPIO inventory and planner boundary, a fresh Hardware Designer session, both handoff paths and a WebAssembly rack replay. The saved firmware project retained the HAT profile and GPIOs. The existing Pico and Compute handoff regression passed on both portable versions.
- The configurator suite passed 73 tests with the private stack fixture skipped because HARDWARE_REPLAY was unset. The public route redirected to Labs sign-in. Authenticated proxy navigation was outside the local replay.
- The [wizard replay](wizard-browser.cjs) planned 64 sounds, 9 surfaces, 7 effects and 6 MIDI tools individually on Pico 2. The edited hardware, Piano and Flute layers, APC Mk2, P85 Wrap, Room and 112 BPM sequencer survived reopening and saving in Firmware Designer. WebAssembly produced audio and a MIDI-only bridge returned the selected note. The RP2350 and RP2040 test images were 122,368 and 70,656 bytes. The browser test checked UF2 headers and family IDs. It also checked the HAT subtotal and GPIO, module counts, R9 selection, ESP32-S3 rack-only transfer and responsive widths.
- No physical checks, device changes, orders or external design transfers. The scope was the hosted commercial finder, wizard and designer interoperability. R596 remains on hold.
