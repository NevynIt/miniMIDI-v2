# Pico Debug Hub

[**R284 · Alpha timing replay**](https://ai.dweomyr.it/minimidi/probe-hub/#r284) · [Measured interference and silent recovery](r284/README.md)

[**R231 · Meter a live block against a frozen spectrum**](https://ai.dweomyr.it/minimidi/probe-hub/#r231) · [Provider, golden vectors and limits](r231/README.md)

[**R259 · Edit a moving pattern on the LCD HAT**](https://ai.dweomyr.it/minimidi/probe-hub/#r259) · [Controller, rendering and golden frames](r259/README.md)

[**R222 · Try the OLED player**](https://ai.dweomyr.it/minimidi/probe-hub/#r222) · [Renderer, packing and golden frames](r222/README.md)

[**R218 · Stall the console**](https://ai.dweomyr.it/minimidi/probe-hub/#r218) · [Nonblocking diagnostics provider and tests](r218/README.md)

[**R271 · Scrub the two SRAM timing traces**](https://ai.dweomyr.it/minimidi/probe-hub/#r271) · [Measured paths and offline acceptance](r271/README.md)

[**R210 · Unplug a virtual controller**](https://ai.dweomyr.it/minimidi/probe-hub/#r210) · [Control input contract, tests and wiring-independent examples](r210/README.md)

[**R204 · Try the 32-frame trace**](https://ai.dweomyr.it/minimidi/probe-hub/#r204) · [FW-T05 contract and PC replay](r204/README.md)

[**R162 · LCD HAT player and controls**](r162/README.md) · [Zero header wiring](r162/WIRING.md) · Offline adapters, six display captures and player replay. The RP2040-PiZero needs an isolated adapter.

**[Use the wired R9 bench](../environment/BENCH.md)** · The shared guide has the port map, console checks, Delta updater and handoff commands.

[**R111 · Frozen R9 handoff**](r111/README.md) · [One-page player card](r111/field-card.pdf) · [Live checklist](https://ai.dweomyr.it/minimidi/probe-hub/#r111). Alpha is on APC Live R110 rev 6 in Panic. Use flash or a resident preset for the demo. Two long Decent Sampler tails dropped out. Earlier R113 and R131 entries are historical.

[**R113 · Alpha OLED for APC Live**](r113/README.md) · [See the simulated screens](https://ai.dweomyr.it/minimidi/probe-hub/#r113). Optional GP36/37 status and Panic for the pinned R105 player. The integration was tested offline and leaves the wired rig unchanged.

[**R131 · Wired R9 handoff**](r131/README.md) · The black hub enumerated Bravo and the USB sound card. Keep GP18–21 as inputs and SD disabled from boot. The probe and Charlie changed USB paths. Rediscover by full UID. Alpha retains R105 in Panic and Delta retains Halo104 with its P3 updater.

[Earlier R95 checks](r95/README.md) · Four service links, seven shared lines and both visual outputs passed.

[Wiring explorer](https://ai.dweomyr.it/minimidi/probe-hub/wiring-explorer.html) · [Four-port simulator](https://ai.dweomyr.it/minimidi/probe-hub/simulator.html?four) · [Public browser simulator](https://nevynit.github.io/miniMIDI-v2/probe-hub/)

**USB-only demos for stock boards** — [Download for Pico, RP2040](artifacts/probe-hub-pico.uf2) · [Download for Pico 2, RP2350](artifacts/probe-hub-pico2.uf2)

On a spare non-W board, hold BOOTSEL while connecting USB, release it and copy the matching demo UF2 onto the mounted drive. Open the new USB serial port at 115200 with DTR enabled. The demo queues a simulated write to slot 1, loses the client, refuses a switch with `ERR BUSY` and discards the write on forced release. Try `SELECT 3`, `CONNECT`, `QUEUE` and `FINISH`, one per line. Both demos run the [shared C++ engine](src/sim.cpp) without driving target wiring. Their UF2 types were checked with picotool. Neither demo has been run on a stock board here.

## Try it without hardware

**Enable sound** in the header plays a short browser preview of the current selection. Further selections play while enabled. **Mute sound** cuts the phrase immediately. Labs on the same origin share the `minimidi.sound` setting and sync changes between tabs. A saved `on` waits for your next preview action. Hiding a tab stops its audio without changing your preference. Missing or invalid settings default to `off`. If storage is blocked, the toggle still works on this page. No preview requires the operator key, a microphone, a MIDI device or a bench speaker.

- In **Workbench**, stay unpaired and try **Run light test**. The browser plays the same tag, pixel and pad sequence. Type a tag, change colours or play the pad grid. Pairing controls real light requests separately.
- In **Findings**, lower the queue depth. Each receiver whose measured peak fills the queue drops an octave. In **TDM timing**, replay eight bits near the cursor. Overlapping enables sound together. Pitch follows the board and the bit observed at receiver A.
- In **Simulator**, each target gets a pitch. Listen for queued writes or a refused handoff. In **Four ports**, swap two targets or stall one reader. A short low note marks a new loss. **Wiring** plays the visible leads in order, sampling up to eight, or the selected circuit and pins.

Open the [signal inspector](web/inspector.html) directly in a browser. Select **First note** and follow a MIDI event through the synth, return and echo. In **Chord**, compare 4× and 1× drive. The self-contained page renders a synthetic C++ route in WebAssembly. With sound enabled, **Both** plays dry then wet, and **Δ** plays their difference. The **Silence** preset stays quiet. See [R26 results, timing and tests](r26/README.md).

Open [the workbench on port 8113](http://127.0.0.1:8113/) or `/minimidi/probe-hub/` through the lab proxy. Choose **Simulator**. Select a target, start debug, queue a write, drop the client and try another target. Use **Force release** and check the discard count. The browser runs compiled C++ in WASM. The static server has no hardware access routes.

```sh
tests/offline.sh                         # native and host tests, linked firmware checks
python3 tools/serve.py                   # 0.0.0.0:8113, if not already running
```

### Check the browser previews

The shared [preview player](tools/preview.js) is embedded in the four existing HTML assets so the offline files and gallery need no extra server routes. After changing it, run `python3 tools/preview.py`. Use `python3 r26/page.py` and `python3 r74/page.py` after editing their corresponding UI sources with the WASM builds present.

```sh
python3 tools/preview.py --check
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python -B tests/browser_sound.py
```

The test uses muted Chromium and local files for the Labs and gallery layouts. Pass the running static server URL as an optional argument to compare the served assets with the checkout. The test substitutes observations and rejects unexpected requests.

## Rebuild

With the [pinned SDK, toolchain and debugprobe reference](docs/operations.md#development) available, run the following from the lab directory.

```sh
tools/baseline.sh                        # unmodified v2.3.1 Pico build
tools/release.sh                        # rebuild all current sources
# Individual builds
tools/build.sh demo pico
tools/build.sh demo pico2
```

[Architecture and resources](docs/architecture.md) · [Control protocol](docs/protocol.md) · [Verification, risks and technical debt](docs/verification.md) · [Design decisions](docs/design-review.md) · [Glossary](GLOSSARY.md) · [Attribution and licenses](licenses/README.md)
