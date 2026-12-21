# Pico Debug Hub

**[Wired R9 commissioning and port map](bringup/README.md)** · The current panel runs the four-port profile. Use [the resident UART updater](bringup/update/README.md) for Delta. The three-port instructions below describe the previous rig.

[Try the browser simulator](https://nevynit.github.io/miniMIDI-v2/probe-hub/) · [Three-YD wiring](https://nevynit.github.io/miniMIDI-v2/probe-hub/wiring.html)

**[R9 wiring explorer](wiring/README.md)** · Open [the recorded four-board panel](https://ai.dweomyr.it/minimidi/probe-hub/wiring-explorer.html) in Labs. Trace GP3, inspect shared strips, edit a lead and save a local copy. The panel combines an RP2350B, two YD-RP2040 boards, a compute Zero and a separate probe. The three-YD guides below describe the earlier bench.

One USB cable to a Waveshare RP2040-Zero gives a Linux host one selectable CMSIS-DAP port, a control console and three independent UARTs. The original harness uses [Zero firmware](artifacts/zero/probe-hub-zero-hub.uf2) · [ELF](artifacts/zero/probe-hub-zero-hub.elf) · [checksum](artifacts/zero/probe-hub-zero-hub.uf2.sha256) · [Python CLI](host/probe).

**Earlier three-YD harness** · [Wire colors and positions](docs/bench-harness.pdf) · [Zero bench UF2](artifacts/zero/probe-hub-zero-bench.uf2) · [Checksum](artifacts/zero/probe-hub-zero-bench.uf2.sha256) · [ELF](artifacts/zero/probe-hub-zero-bench.elf)

Use the **bench** profile for A on Zero GP26–29, B on GP0–3 and C on GP4–7. Keep earlier profiles idle on this wiring. B uses purple GP3 for SWCLK and blue GP2 for SWDIO. Follow the [changeover and UART role check](docs/operations.md#long-edge-wiring-and-yd-roles) before driving any slot.

**Probe Hub workbench** · [Live page · sign-in required](https://ai.dweomyr.it/minimidi/probe-hub/) · [Results and measurements](docs/quiet-bench-results.md) · [Local setup](experiments/README.md) · [Shared workbench UF2](artifacts/probe-hub-workbench.uf2) · [Checksum](artifacts/probe-hub-workbench.uf2.sha256) · [ELF](artifacts/probe-hub-workbench.elf)

**Original UART fixture for all three YDs** · [Shared UF2](artifacts/probe-hub-yd.uf2) · [Checksum](artifacts/probe-hub-yd.uf2.sha256) · [ELF for SWD](artifacts/probe-hub-yd.elf) · [Identify, reboot or enter BOOTSEL over UART](docs/operations.md#yd-commands-over-uart)

**USB-only demos for stock boards** — [Download for Pico, RP2040](artifacts/probe-hub-pico.uf2) · [Download for Pico 2, RP2350](artifacts/probe-hub-pico2.uf2)

On a spare non-W board, hold BOOTSEL while connecting USB, release it and copy the matching demo UF2 onto the mounted drive. Open the new USB serial port at 115200 with DTR enabled. The demo queues a simulated write to slot 1, loses the client, refuses a switch with `ERR BUSY` and discards the write on forced release. Try `SELECT 3`, `CONNECT`, `QUEUE` and `FINISH`, one per line. Both demos run the [shared C++ engine](src/sim.cpp) without driving target wiring. Their UF2 types were checked with picotool. Neither demo has been run on a stock board here.

## Bench status

**R74 · Four-port spare** · [Rehearse a swap offline](https://ai.dweomyr.it/minimidi/probe-hub/simulator.html?four) · [Connector guide](r74/connectors.pdf) · [Candidate build, measurements and R49 checklist](r74/README.md). The installed probe keeps its separate three-port profile.

**R38 · Keep GP4, GP5 and GP6 separate.** [Replay the measured enables](https://ai.dweomyr.it/minimidi/probe-hub/#r38) or [inspect the evidence and R39 limits](r38/README.md). One missed sync produced 304 bit positions with two enabled drivers on separate wires. No positive electrical margin was established.

**Three-YD measurement fixture** · [Bench handback](../environment/BENCH.md). The Zero runs `1.0-bench-6584c859e5bb`. A, B and C run the shared workbench image `01604f693d9d` with [verified slot identities](docs/results/usb-handback.log). B controls the display and strip. C hosts the powered hub and APC lights. The temporary firmware that runs A’s USB device, the black hub and TDM is available in [experiments](experiments/README.md).

In the [silent trials](docs/quiet-bench-results.md), all six TDM paths ran at 48 kHz for over 31 minutes without detected frame loss. Short event deadlines, long display writes and USB restarts exposed separate failure modes. The microSD reports locked. Keep both speakers off until Jill explicitly enables them.

**Earlier single-target setup** · Zero build `1.0-hub-1a19c9020ddc`. USB updates, rollback, all five functions, programming and debugging Target 1, SWD resets and interrupted-session recovery [passed on the bench](docs/commissioning.md). The original Target 1 ran the [SWD fixture](artifacts/probe-hub-target.uf2). See [measurements and remaining tests](docs/verification.md).

**Wiring three YD-RP2040 boards** takes [five connections per target](docs/wiring.md). Use SWD for programming and reset, crossed UART pairs for tests, separate target power and common ground. Leave RUN disconnected. UART pairs start released.

The [breadboard drawing](docs/bench-physical.svg) shows the upper white power inlet feeding the center rails. Select **PIO USB** on the [interactive map](docs/bench-map.html) to trace the lower breakout. One 5 V charging port on C’s powered hub feeds the white inlet and the lower V pad through the center rail. The 12 V brick connects only to the hub. Keep that port away from the PC. The [signal diagram](docs/bench.svg) shows how the boards communicate. The [build guide](docs/bench-build.md) includes [five power and USB sheets](docs/bench-power.pdf), the [pin chart](docs/bench-pinout.svg) and [wire checklist](docs/bench-wires.csv). Slots 1, 2 and 3 correspond to A main, B black hub device and C powered hub host.

The [common YD definition](src/yd_bench.hpp) uses GP26 and GP27 pulled up at boot. Ground both for A, only GP26 for B or only GP27 for C. Both open selects diagnostics. Both fixtures report the detected role and board ID via `probe role N`. The original UART fixture leaves all application peripherals idle. The workbench fixture enables B’s visuals on request and starts C’s native USB host. Use the [visual checks](../environment/WEBCAM.md#verify-a-visible-output) once an application drives the displays.

[R30 · Quiet-room follow-up](docs/results/r30/README.md) compares both mics at two frequencies and gives conservative short-burst levels. [R01 · Both speakers through both microphones](docs/results/r01/README.md) records the four measured paths, early stops and verified return to silent firmware. The [temporary test fixture](experiments/r01/README.md) has no web controls.

## Operate the hub

Run commands from `labs/probe-hub` in this checkout. Use an exclusively assigned Zero. See [installation and recovery](docs/operations.md) for the first flash, restoring a build and host dependencies.

```sh
export PATH="$PWD/host:$PATH"
probe list
probe info
probe version
probe status
probe pins 1
probe selftest
probe diagnostics
```

After commissioning, `probe flash 1 firmware.elf` identifies the target, programs and reads it back via stock OpenOCD, then triggers a watchdog reboot. `probe debug 1` holds the slot for GDB. `probe reset 1` uses SWD. A quiet debugger keeps ownership. After a dead client, `probe release force` clears stale work without resuming or resetting the target. For a confirmed serial pair use `probe uart 1 on` and `probe monitor 1`.

## Try the physical workbench

Open the [protected page](https://ai.dweomyr.it/minimidi/probe-hub/), choose **Pair controls** and enter the operator key. **Run light test** shows MIDI on B’s OLED, walks three colours across the strip and APC, then clears both. **10 packets** checks one board’s bidirectional UART frames. **Check USB** queries C for the two hub controllers and three USB devices. **Findings** describes the bench experiments, including the SD lock. Only the assigned operator may drive the bench. See [server setup, tests and firmware](experiments/README.md).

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
tools/build.sh hub
HUB_REV=6584c859e5bb tools/build.sh bench
HUB_REV=d90b642662ab tools/build.sh sides
HUB_REV=1cde8cb4424d tools/build.sh yd
tools/build.sh demo pico
tools/build.sh demo pico2
```

[Architecture and resources](docs/architecture.md) · [Control protocol](docs/protocol.md) · [Verification, risks and technical debt](docs/verification.md) · [Design decisions](docs/design-review.md) · [Glossary](GLOSSARY.md) · [Attribution and licenses](licenses/README.md)
