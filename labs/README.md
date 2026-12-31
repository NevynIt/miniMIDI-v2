# miniMIDI Labs

[**▶ Open the browser gallery**](https://nevynit.github.io/miniMIDI-v2/) · [**Start Studio**](https://nevynit.github.io/miniMIDI-v2/studio/) · [**Hardware Designer**](../configurator/README.md) · [**C++ Library (Labs login)**](https://ai.dweomyr.it/minimidi/cpp/) · [**Contracts**](contract-design/web/) · [**Playable examples (Labs login)**](https://ai.dweomyr.it/minimidi/contracts/) · [Pico and Pico 2 downloads](#uf2-downloads) · [Experiment briefs](#experiments)

Press **Simulate Pico** in Studio to play without hardware. The [public gallery](https://nevynit.github.io/miniMIDI-v2/) runs static builds of the musical workbenches and Probe Hub simulator. The physical bench and server tools stay behind the Labs login. [How to refresh the site](../docs/showcase/README.md)

The [shared requirements](../docs/one-minimidi.md) describe how these modules work together across platforms.

**Modular firmware research:** [Coordinator handoff and 81 proposed rounds](firmware-rounds/README.md). Covers the 57 development units, dependency ordering, reusable handoffs and separate HAL/timing qualification. Planning only; follow the shared queue's authorization and claim rules.

**Contract Design Labs:** [Coordinator handoff and two-pass review programme](contract-design/README.md). Twelve sequential contract designs with four persistent roles, followed by eight focused validation experiments. The earlier prototypes are evidence, not the final ABI. Registration and dispatch use the shared queue.

These experiments build on the original miniMIDI code and turn unfinished ideas into reusable modules.

```text
Original code + unfinished ideas
               |
       Complete C++ experiment
          /              \
   Native PC        WASM workbench
               |
       Later Pico integration
```

Each agent owns a whole experiment, not just its first demo. [AGENTS.md](AGENTS.md) contains the shared essentials; architecture, workflow and depth are otherwise the agent's responsibility. Meaningful testing supports development across the full scope rather than repeatedly gating a small subset.

**[Midnight Glass](ORCHESTRATION.md#midnight-glass)** brings Patchbay, sequencer and DSP-VM together. Explore [one graph for a playable rig](orchestration/GRAPH.md), [events, shared values and audio](orchestration/BUFFERS.md) and [the scope reviews](orchestration/REVIEW.md) for the independent experiments and questions for Jill.

## UF2 downloads

Choose the image for your board. Hold BOOTSEL while connecting the board by USB, release it and copy the UF2 onto the mounted drive. This replaces the existing firmware. Open the linked lab guide for first steps and hardware test results.

| Lab and demo | Pico (RP2040) | Pico 2 (RP2350) | Try it |
| --- | --- | --- | --- |
| [USB · Studio](usb-descriptors/STUDIO.md) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-studio-pico.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-studio-pico2.uf2) | Open START.HTM on STUDIO to play and edit the six sets. |
| [USB · Studio + Solo](usb-descriptors/r88/README.md) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-Studio-Solo-pico.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-Studio-Solo-pico2.uf2) | Preview the switch from Studio to four voices and mono recording. Tested offline only. |
| [APC Live](apc-emulator/performance/README.md#board-preview) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/apc-emulator/artifacts/APC-Live-pico.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/apc-emulator/artifacts/APC-Live-pico2.uf2) | Open START.HTM on APCLIVE or play the first USB MIDI port. Offline-tested preview. Installing erases previous saves. A direct APC needs a separate USB host interface. |
| [USB · Ensemble](usb-descriptors/ENSEMBLE.md) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-ensemble-pico.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-ensemble-pico2.uf2) | Explore the four offline editors. |
| [DSP-VM · Glass Tide](dsp-vm/README.md) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/dsp-vm/artifacts/dsp-vm-tide-pico-rp2040.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/dsp-vm/artifacts/dsp-vm-tide-pico2-rp2350.uf2) | Listen to the eight-bar score over USB. |
| [DSP-VM · Harmony](dsp-vm/README.md#put-harmony-on-a-board) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/dsp-vm/artifacts/dsp-vm-pico-rp2040.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/dsp-vm/artifacts/dsp-vm-pico2-rp2350.uf2) | Play C4 and monitor the chord over USB audio and MIDI. |
| [Patchbay · Night Ferry](patchbay/README.md#night-ferry-on-a-board) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/patchbay/artifacts/patchbay-pico-rp2040.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/patchbay/artifacts/patchbay-pico2-rp2350.uf2) | Monitor the stereo USB song. Open `START.HTM` on FERRY to rewire it live. |
| [Sequencer · Night Train](sequencer/README.md) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/sequencer/artifacts/sequencer-pico-rp2040.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/sequencer/artifacts/sequencer-pico2-rp2350.uf2) | Monitor the Night Train arrangement over USB. |
| [Audio Buffers · Switchback](audio-buffers/README.md) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/audio-buffers/artifacts/switchback-pico.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/audio-buffers/artifacts/switchback-pico2.uf2) | [Compare the dry sound and echo](https://nevynit.github.io/miniMIDI-v2/audio-buffers/). Both stock boards still need a USB listening check. |
| [USB · Duet](usb-descriptors/DUET.md) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-duet.uf2) | Unavailable | Open `START.HTM` on the DUET drive. |
| [USB · Six-port instrument](usb-descriptors/README.md#flash-and-play-offline) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-play.uf2) | Unavailable | Open `START.HTM` on the MINIMIDI drive. |

**Standalone USB host experiment** · [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-host-pico.uf2) · [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-host-pico2.uf2). These builds use the USB port to host peripherals and require extra equipment. Read the [hardware setup](usb-descriptors/USB-HOST.md) first. They do not present a drive to the computer after boot.

**[Probe Hub serial simulator](probe-hub/README.md)** · [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/probe-hub/artifacts/probe-hub-pico.uf2) · [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/probe-hub/artifacts/probe-hub-pico2.uf2). Use the separate Zero firmware for the physical probe.

**No published UF2 yet** · Stack Boot, Object Store and Lua Runtime. [Virtual Rig](virtual-rig/README.md) and [mMedia](mmedia/README.md) run in the browser.

## Experiments

The [active registry](environment/labs.json) drives provisioning. Each workbench uses the authenticated path `/minimidi/<lab>/`. An assignment can be active while its server is offline.

| Active lab | Port | Responsibility |
| --- | ---: | --- |
| [dsp-vm](dsp-vm/BRIEF.md) | 8101 | Instruments, audio effects, MIDI processing and mixed programs |
| [stack-boot](stack-boot/BRIEF.md) | 8102 | Safe startup, discovery, identity, allocation, commissioning, recovery and firmware updates |
| [apc-emulator](apc-emulator/BRIEF.md) | 8103 | [APC Live](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/), [MIDI monitor](https://nevynit.github.io/miniMIDI-v2/apc-emulator/) and [switchable surfaces](https://nevynit.github.io/miniMIDI-v2/apc-emulator/surfaces.html) for routing, sequencing and mixing |
| [audio-buffers](audio-buffers/BRIEF.md) | 8104 | Audio buffering, physical TDM and inter-board messaging |
| [object-store](object-store/BRIEF.md) | 8105 | Objects, flash, SD, VFS and read-only USB snapshots |
| [virtual-rig](virtual-rig/BRIEF.md) | 8106 | [Connect instruments, mixer and sequencer](https://nevynit.github.io/miniMIDI-v2/virtual-rig/) across browser tabs |
| [mMedia](mmedia/README.md) | 8107 | [Try the sample browser](https://nevynit.github.io/miniMIDI-v2/mmedia/), play local SoundFonts and Decent Sampler presets, and compare banks |
| [lua-runtime](lua-runtime/BRIEF.md) | 8108 | Scripted control, bindings and binary packing |
| [patchbay](patchbay/BRIEF.md) | 8109 | MIDI and audio connections, effect chains and Returns |
| [sequencer](sequencer/BRIEF.md) | 8110 | Musical timing, recording, playback and automation |
| [usb-descriptors](usb-descriptors/BRIEF.md) | 8111 | USB descriptors, composite devices and host validation |
| [probe-hub](probe-hub/BRIEF.md) | 8113 | [Four-port bench](environment/BENCH.md), SWD, UART and visual checks |
| [hardware-design](hardware-design/BRIEF.md) | — | Physical schematics, PCB layout, SPICE and fabrication handoff |

**Retired as independent labs** · [Synth Engine](synth-engine/BRIEF.md) and [Fixed Point](fixed-point/BRIEF.md) remain references for DSP-VM and other consumers. [Diagnostics](diagnostics/BRIEF.md) continues in Probe Hub. Stack Boot takes over port 8102.

**Parked** · [Config Compiler](config-compiler/BRIEF.md) and [Parser Engine](parser-engine/BRIEF.md) retain their briefs and work for later. Parked and retired labs have static reference pages at their original paths and no active port. Keep their branches and existing checkouts intact.

Use simulated neighbours for independent work. Check the [shared bench handback and peripheral map](environment/BENCH.md) before physical tests. Use the [read-only camera](environment/WEBCAM.md#verify-a-visible-output) for visible checks.

## Development environment

The optional [shared Docker environment](environment/README.md) provides one persistent Codex Remote Control host, the native/Pico/WASM toolchains, browser/audio tooling and independent Git worktrees. Manage sessions directly from the phone; no factory is involved. The environment has been built and started on Jill's server.

## Agent skills

A small selection of upstream skills is available across all labs, not a mandatory workflow. The full experiment remains the deliverable. From `labs/environment/`, run `./labs.sh skills` to install into the running container, or `./labs.sh up` for normal setup.

| Collection | Selected skills |
| --- | --- |
| [Matt Pocock](https://github.com/mattpocock/skills) | grill-me, grill-with-docs, diagnosing-bugs, codebase-design, research, handoff, retro, teach; supporting grilling, domain-modeling, writing-for-agents |
| [Lauren Tan — PStack](https://github.com/cursor/plugins/tree/main/pstack) | sharpen, why, benchmark-checklist, ketchup, four engineering principles; supporting bro |
| [Visual Explainer](https://github.com/nicobailon/visual-explainer) | Interactive visual explanations and HTML diagrams |
| [Ponytail](https://github.com/DietrichGebert/ponytail) | Reuse code and avoid overengineering while completing the task |
| [Playwright Interactive](https://github.com/openai/skills/tree/main/skills/.curated/playwright-interactive) | Interactive browser debugging and workbench checks |

**[Skills guide](SKILLS.md)** — when to use each skill, example prompts, and discovery in existing sessions.

Sources and pinned revisions are recorded in [the installer](environment/install-skills.py). No automatic upstream updates. Skills must not override local-only Git, hardware ownership, or other Labs boundaries. In Codex, invoke a skill by name (e.g. `$grill-me`), or ask the agent to read the installed skill if the client doesn't provide a picker.

## Structure and starter

Use `include/`, `src/`, `tests/`, `web/` and platform adapters as a common starting layout. Add examples, benchmarks and documentation when useful; adapt the structure rather than maintaining empty folders or prescribed reports.

The [template](_template/README.md) provides build commands, a disposable C++ example and WASM plumbing. Use or adapt it; validating every scaffold feature is not a separate project before experiment work.

```sh
python3 labs/tools/new_lab.py stack-boot          # preview
python3 labs/tools/new_lab.py stack-boot --apply  # preserve existing brief
```

The helper refuses collisions rather than overwriting work. Labs remain independently buildable; sharing useful code is welcome, but an unfinished sibling need not become a blocker.

## Original work and status

Source references start at [miniMIDI `0554c951`](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5). Explore related code and history as needed. Briefs describe assignments, not claims that those capabilities already work.

See the [DSP](dsp-vm/README.md), [Lua](lua-runtime/README.md) and [USB](usb-descriptors/README.md) workbenches for existing work. The starter's [recorded checks](_template/docs/verification.md) are separate from experiment results. PC/browser results do not establish physical Pico timing or hardware correctness.
