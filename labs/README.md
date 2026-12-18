# miniMIDI Labs

Complete and expand the experiments started in the original miniMIDI: reuse as much useful work as possible, understand it, and turn it into modules we can build on.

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
| [USB · Ensemble](usb-descriptors/ENSEMBLE.md) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-ensemble-pico.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-ensemble-pico2.uf2) | Explore the four offline editors. |
| [DSP-VM · Glass Tide](dsp-vm/README.md) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/dsp-vm/artifacts/dsp-vm-tide-pico-rp2040.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/dsp-vm/artifacts/dsp-vm-tide-pico2-rp2350.uf2) | Listen to the eight-bar score over USB. |
| [DSP-VM · Harmony](dsp-vm/README.md#put-harmony-on-a-board) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/dsp-vm/artifacts/dsp-vm-pico-rp2040.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/dsp-vm/artifacts/dsp-vm-pico2-rp2350.uf2) | Play C4 and monitor the chord over USB audio and MIDI. |
| [Patchbay · Night Ferry](patchbay/README.md#night-ferry-on-a-board) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/patchbay/artifacts/patchbay-pico-rp2040.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/patchbay/artifacts/patchbay-pico2-rp2350.uf2) | Monitor the stereo USB song. Open `START.HTM` on FERRY to rewire it live. |
| [Sequencer · Night Train](sequencer/README.md) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/sequencer/artifacts/sequencer-pico-rp2040.uf2) | [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/sequencer/artifacts/sequencer-pico2-rp2350.uf2) | Monitor the Night Train arrangement over USB. |
| [USB · Duet](usb-descriptors/DUET.md) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-duet.uf2) | Unavailable | Open `START.HTM` on the DUET drive. |
| [USB · Six-port instrument](usb-descriptors/README.md#flash-and-play-offline) | [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-play.uf2) | Unavailable | Open `START.HTM` on the MINIMIDI drive. |

**Standalone USB host experiment** · [Pico UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-host-pico.uf2) · [Pico 2 UF2](https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/labs/usb-descriptors/artifacts/miniMIDI-host-pico2.uf2). These builds use the USB port to host peripherals and require extra equipment. Read the [hardware setup](usb-descriptors/USB-HOST.md) first. They do not present a drive to the computer after boot.

**No published UF2 yet** · Audio buffers, configuration compiler, diagnostics, fixed point, Lua runtime, object store, parser engine and synth engine.

## Experiments

| Lab | Intended result |
| --- | --- |
| [synth-engine](synth-engine/BRIEF.md) | Reference sounds, operator development and comparisons for the DSP-VM instrument runtime |
| [fixed-point](fixed-point/BRIEF.md) | Reusable arithmetic, conversions, numerical policies and performance exploration |
| [dsp-vm](dsp-vm/BRIEF.md) | Author and debug instruments, effects, [MIDI processing and mixed programs](dsp-vm/SCOPE.md#midi-signal-processing) |
| [audio-buffers](audio-buffers/BRIEF.md) | Multitrack buffering, scheduling, synchronization and logical TDM exploration |
| [object-store](object-store/BRIEF.md) | Persistent objects, references, updates, recovery and compaction |
| [config-compiler](config-compiler/BRIEF.md) | Configuration language, compiler, linking and usable binary packages |
| [parser-engine](parser-engine/BRIEF.md) | Parsing, grammar tooling, regex, replacement and understandable execution |
| [lua-runtime](lua-runtime/BRIEF.md) | Scripted control, bindings, consoles and binary packing |
| [patchbay](patchbay/BRIEF.md) | MIDI and audio connections, ordered effects at either end and explicit Returns |
| [sequencer](sequencer/BRIEF.md) | Live arpeggiation, musical scheduling, recording, overdubs, loops, transport and automation |
| [usb-descriptors](usb-descriptors/BRIEF.md) | Working Pico composite USB firmware, multichannel audio/MIDI, descriptor tooling and real-host validation |
| [diagnostics](diagnostics/BRIEF.md) | Logging, filtering, sinks, buffering and useful failure diagnostics |
| [probe-hub](probe-hub/BRIEF.md) | Headless three-target SWD, reset, serial monitoring and probe updates |

**Parallel scope review.** Patchbay, sequencer and DSP-VM can rehearse independently with simulated neighbours. DSP-VM runs the [MIDI program tests](dsp-vm/SCOPE.md#independent-experiment) alongside the audio tests to see how much execution code they can share. Audio buffers can investigate logical TDM and clock behaviour separately. Physical multi-Pico timing requires hardware evidence. The [USB experiment](usb-descriptors/README.md) uses operator-authorized hardware.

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
python3 labs/tools/new_lab.py synth-engine          # preview
python3 labs/tools/new_lab.py synth-engine --apply  # preserve existing brief
```

The helper refuses collisions rather than overwriting work. Labs remain independently buildable; sharing useful code is welcome, but an unfinished sibling need not become a blocker.

## Original work and status

Source references start at [miniMIDI `0554c951`](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5). Explore related code and history as needed. Briefs describe assignments, not claims that those capabilities already work.

See the [DSP](dsp-vm/README.md), [Lua](lua-runtime/README.md) and [USB](usb-descriptors/README.md) workbenches for existing work. The starter's [recorded checks](_template/docs/verification.md) are separate from experiment results. PC/browser results do not establish physical Pico timing or hardware correctness.
