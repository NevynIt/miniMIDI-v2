# miniMIDI Labs — agent guidance

Use [One miniMIDI experience](../docs/one-minimidi.md) for shared behaviour. For a cross-platform change, check the affected surfaces and update the common replay expectation. Report gaps and the tested revision in the existing handoff. A focused experiment stays within its assigned scope.

Use [RP2350 and 8 MiB PSRAM](orchestration/rounds/TARGET.md) as the expanded hardware design target. For each build, use its actual resource budget. Check the [handback](environment/BENCH.md) and current assignment before any use. External memory remains a model until verified.

For a [queued follow-up](orchestration/rounds/README.md), the selected round defines this session's scope and acceptance checks. Read the underlying lab brief for context. Jill can start rounds directly with each lab or through the coordinator. Different IDs can run in parallel. Use the primary helper at `/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py` to claim your round once or verify the coordinator's claim. Share evidence and stop after reporting. The full lab deliverables below apply to full lab assignments.

**Contract Design stages:** when assigned a CD design stage, follow [the contract-design workflow](contract-design/WORKFLOW.md) and exact stage brief. These are design-only assignments, not full lab builds: do not create production implementations, UF2s, hardware tests or extra servers. Final documented C++ headers, small compile-checked examples, independent reviews and read-only hosted documentation are the deliverables. Subsequent validation rounds have their own scope.

**Complete the whole experiment in `BRIEF.md`, building on Jill's original work.** A small demo is progress, not the deliverable.

- **Reuse first.** Read the original code and notes; retain useful implementations, concepts and terminology. Explain substantial replacements and preserve attribution/licenses.
- **Own the solution.** Choose architecture, tools, dependencies and implementation order. Resolve ordinary design questions yourself and develop the brief's full breadth, including its unfinished parts.
- **Make it usable.** Deliver portable C++ for native PC and WASM, with an interactive workbench running the actual C++ implementation. Separate hardware dependencies and keep Pico portability in view.
- **Test while advancing.** Cover the feature set, important edge cases and regressions. Investigate real numerical/performance risks and fix failures; exhaustive testing of a tiny subset is not a gate for developing the rest. Report actual results and uncertainty.
- **Explain what matters.** A concise README with commands, recovered functionality, important changes and remaining limitations is enough. Add diagrams, examples or deeper documentation where useful; no mandatory report collection.
- **Work independently.** Own your lab and improve supporting scaffolding as needed. Reuse code without waiting for unfinished siblings. Preserve others' work and keep unrelated firmware/hardware unchanged.

Aim for a coherent, working experiment across its intended scope. Keep unfinished capabilities visible rather than silently narrowing completion. Missing target hardware need not block PC/WASM work.

## Hardware responsibilities

[Hardware Design](hardware-design/BRIEF.md) is a design-only seat. Its brief defines CAD and verification deliverables for work under the repository’s hardware directory.

Use the [active assignments](README.md#experiments). Preserve parked and retired checkouts. [Stack Boot](stack-boot/BRIEF.md) owns startup, discovery, allocation, commissioning and update policy. [Audio Buffers](audio-buffers/BRIEF.md) owns physical TDM and inter-board traffic. [Object Store](object-store/BRIEF.md) owns flash, SD, the VFS and read-only snapshots. [Probe Hub](probe-hub/BRIEF.md) owns bench access tooling, physical UART tests and diagnostics.

## Shared hardware bench

Use the [current bench guide](environment/BENCH.md) at `/workspace/miniMIDI-v2/labs/environment/BENCH.md` for the port map, power, commands and release. One operator at a time. Keep hardware control off HTTP and [camera frames](environment/WEBCAM.md#verify-a-visible-output) private.

- Flash the assigned targets with the firmware you need. Skip backups and restores. Leave any silent, reflashable build installed. Record the build and update route at handoff.
- Keep the probe firmware intact. **Delta is UART only on P3.** Use `bringup/delta` from `/workspace/labs/probe-hub/labs/probe-hub`. Every app must preserve the resident loader and accept the next UART update. Never give Delta a full-board UF2.

## Musical responsibilities

[Patchbay](patchbay/BRIEF.md) connects MIDI and audio ports and orders effects. [DSP-VM](dsp-vm/BRIEF.md) owns audio, [MIDI processing](dsp-vm/SCOPE.md#midi-signal-processing) and mixed programs in one lab. [Sequencer](sequencer/BRIEF.md) owns musical timing and event recording. Check [the shared scope](ORCHESTRATION.md#proposed-ownership) for surface, editor and transport responsibilities.

## What every lab must deliver

### A workbench reachable from outside Docker

Run the workbench on `0.0.0.0` inside the Labs container using your lab's port in [labs.json](environment/labs.json). Binding only to `127.0.0.1` inside Docker prevents the host proxy from reaching it. Keep the workbench running for Jill to try and document the start command. If the host already serves your build on that port, refresh and verify it instead of launching a competing server.

Serve only the workbench and its intended endpoints. Use relative asset and API URLs so it works under `/minimidi/<lab>/`. Check the page and a real asset through the container's network address. Leave host port mappings and Cloudflare Access in place. See [host checks](environment/README.md#workbench-access).

### Return to the Labs index

Make the **top-left miniMIDI symbol and wordmark** one keyboard-accessible link to the Labs index on every hosted workbench, demo and subpage. Use a real anchor with an accessible name. The authenticated index is `/minimidi`. The [public gallery build](../docs/showcase/README.md) uses relative links to its own root, including from nested pages. Keep in-app navigation separate. Check that clicking the symbol or pressing Enter on the link returns to the correct index even when the visitor opened a demo directly.

### Two ready-to-flash demos

Build and commit two separate UF2 files in your lab's `artifacts/` directory. Include the demo source and reproducible build commands. Refresh both binaries when the demo changes.

| Stock board | Pico SDK setting | Suggested filename |
| --- | --- | --- |
| Raspberry Pi Pico (RP2040) | `PICO_BOARD=pico` | `<lab>-pico-rp2040.uf2` |
| Raspberry Pi Pico 2 (RP2350) | `PICO_BOARD=pico2` | `<lab>-pico2-rp2350.uf2` |

Make a real feature easy to try on either plain, non-W board with a USB data cable and no add-on hardware. Include a working example at startup or a simple interaction over USB. A link probe or blink test alone is insufficient.

Put **direct download links** for both boards near the top of the lab README. Explain how to hold BOOTSEL while connecting, copy the matching UF2 to the mounted drive, and try the first interaction. Say what to expect. Check each UF2's target and distinguish build checks from results on physical boards. Only use the [shared bench](environment/USB.md) when authorized.
