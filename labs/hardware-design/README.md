# Hardware Design Lab

[Board finder on Labs](https://ai.dweomyr.it/minimidi/configurator/hardware-design/) · [Assignment](BRIEF.md) · [Design principles](../../docs/design-principles.md) · [Board research](../../docs/board-survey.md)

Hardware Designer hosts this guide through its [existing authenticated route](../../configurator/HOST.md). **Board guide** opens a new tab to preserve edits. The lab has no separate port.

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
```

Update product records in [publish.py](publish.py) along with the survey. The script refreshes HTML, CSV and the catalogue module from the English documents and [template](research.html). Serve the complete [web directory](../../configurator/web/) with its library and references. The browser test uses the two running lab origins on 8115 and 8103. Set the first URL to the host's lab interface when loopback is unavailable.

If processor IDs change, regenerate the Firmware Designer reader with the same model. The primary checkout supplies the existing reader entry point and build script. On this branch, using esbuild 0.28.2, the equivalent command from the repository root is

```sh
(cd configurator && esbuild --sourcefile=firmware-reader.mjs --bundle --platform=browser \
  --format=esm --external:node:* --minify \
  --outfile=../labs/apc-emulator/web/standard/designer/hardware.js \
  < /workspace/miniMIDI-v2/configurator/firmware-reader.mjs)
```

Deploy the guide directory, the Hardware Designer receiver in app.mjs, its hardware model and the corresponding Firmware Designer bundle together. Preserve the existing primary checkout's Firmware Designer button and handler. The 8103 service serves the APC lab checkout. Compare its served bundle to the generated file. An older reader can refuse a valid new board as a stale snapshot.

## Replay record · 1 January 2027

- 45 commercial entries and 27 selectable features. The [model replay](guide-check.mjs) passed 895 cases including single boards, supported combinations, repeated modules, GPIO assertions and rejection of altered processor data.
- The [browser replay](guide-browser.cjs) passed at 320, 390, 768 and 1280 pixels on the live service origins. It checked the ESP32-S3 GPIO inventory and planner boundary, a fresh Hardware Designer session, both handoff paths and a WebAssembly rack replay. The saved firmware project retained the HAT profile and GPIOs. The existing Pico and Compute handoff regression passed on both portable versions.
- The configurator suite passed 73 tests with the private stack fixture skipped because HARDWARE_REPLAY was unset. The public route redirected to Labs sign-in. Authenticated proxy navigation was outside the local replay.
- No physical checks, device changes, orders or external design transfers. The scope was the hosted commercial finder and designer interoperability. R596 remains on hold.
