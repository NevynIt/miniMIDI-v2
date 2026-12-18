# miniMIDI Labs — agent guidance

**Complete the whole experiment in `BRIEF.md`, building on Jill's original work.** A small demo is progress, not the deliverable.

- **Reuse first.** Read the original code and notes; retain useful implementations, concepts and terminology. Explain substantial replacements and preserve attribution/licenses.
- **Own the solution.** Choose architecture, tools, dependencies and implementation order. Resolve ordinary design questions yourself and develop the brief's full breadth, including its unfinished parts.
- **Make it usable.** Deliver portable C++ for native PC and WASM, with an interactive workbench running the actual C++ implementation. Separate hardware dependencies and keep Pico portability in view.
- **Test while advancing.** Cover the feature set, important edge cases and regressions. Investigate real numerical/performance risks and fix failures; exhaustive testing of a tiny subset is not a gate for developing the rest. Report actual results and uncertainty.
- **Explain what matters.** A concise README with commands, recovered functionality, important changes and remaining limitations is enough. Add diagrams, examples or deeper documentation where useful; no mandatory report collection.
- **Work independently.** Own your lab and improve supporting scaffolding as needed. Reuse code without waiting for unfinished siblings. Preserve others' work and keep unrelated firmware/hardware unchanged.

Aim for a coherent, working experiment across its intended scope. Keep unfinished capabilities visible rather than silently narrowing completion. Missing target hardware need not block PC/WASM work.

## Hardware responsibilities

Use the [active assignments](README.md#experiments). Preserve parked and retired checkouts. [Stack Boot](stack-boot/BRIEF.md) owns startup, discovery, allocation, commissioning and update policy. [Audio Buffers](audio-buffers/BRIEF.md) owns physical TDM and inter-board traffic. [Object Store](object-store/BRIEF.md) owns flash, SD, the VFS and read-only snapshots. [Probe Hub](probe-hub/BRIEF.md) owns bench access tooling, physical UART tests and diagnostics.

Only the assigned operator may drive the [bench](environment/USB.md). Other sessions can observe the [read-only webcam](environment/WEBCAM.md) when enabled. Keep private captures out of Git and hardware controls off the web proxy.

## Musical responsibilities

[Patchbay](patchbay/BRIEF.md) connects MIDI and audio ports and orders effects. [DSP-VM](dsp-vm/BRIEF.md) owns audio, [MIDI processing](dsp-vm/SCOPE.md#midi-signal-processing) and mixed programs in one lab. [Sequencer](sequencer/BRIEF.md) owns musical timing and event recording. Check [the shared scope](ORCHESTRATION.md#proposed-ownership) for surface, editor and transport responsibilities.

## What every lab must deliver

### A workbench reachable from outside Docker

Run the workbench on `0.0.0.0` inside the Labs container using your lab's port in [labs.json](environment/labs.json). Binding only to `127.0.0.1` inside Docker prevents the host proxy from reaching it. Keep the workbench running for Jill to try and document the start command. If the host already serves your build on that port, refresh and verify it instead of launching a competing server.

Serve only the workbench and its intended endpoints. Use relative asset and API URLs so it works under `/minimidi/<lab>/`. Check the page and a real asset through the container's network address. Leave host port mappings and Cloudflare Access in place. See [host checks](environment/README.md#workbench-access).

### Two ready-to-flash demos

Build and commit two separate UF2 files in your lab's `artifacts/` directory. Include the demo source and reproducible build commands. Refresh both binaries when the demo changes.

| Stock board | Pico SDK setting | Suggested filename |
| --- | --- | --- |
| Raspberry Pi Pico (RP2040) | `PICO_BOARD=pico` | `<lab>-pico-rp2040.uf2` |
| Raspberry Pi Pico 2 (RP2350) | `PICO_BOARD=pico2` | `<lab>-pico2-rp2350.uf2` |

Make a real feature easy to try on either plain, non-W board with a USB data cable and no add-on hardware. Include a working example at startup or a simple interaction over USB. A link probe or blink test alone is insufficient.

Put **direct download links** for both boards near the top of the lab README. Explain how to hold BOOTSEL while connecting, copy the matching UF2 to the mounted drive, and try the first interaction. Say what to expect. Check each UF2's target and distinguish build checks from results on physical boards. Only use the [shared bench](environment/USB.md) when authorized.
