# miniMIDI lab checkouts

Follow the [shared experiment ledger](labs/orchestration/rounds/README.md). Only Jill starts or resumes rounds, through the coordinator or directly with a lab. Different rounds can run in parallel, each with one owner. Use `python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py` from any Labs checkout. Record the handoff and stop after the requested work. Status and reprioritization start nothing.

Use [direct agent messages](labs/environment/README.md#direct-agent-messages) for technical questions. Run `minimidi-dm` to list peers, `minimidi-dm --check NAME` to verify a recipient, then `minimidi-dm NAME "question"` to contact that agent directly.

For shared behaviour and releases, use [One miniMIDI experience](docs/one-minimidi.md). From a worktree that predates it, read `/workspace/miniMIDI-v2/docs/one-minimidi.md`. Carry affected targets and replay checks into the handoff so the next set of builds stays aligned.

On a `labs/<name>` branch, the experiment lives in `labs/<name>/`. Start with [lab guidance](labs/AGENTS.md), that folder’s `BRIEF.md` and the [lab index](labs/README.md#experiments).

On every hosted lab page, link the top-left miniMIDI symbol and wordmark [back to the Labs index](labs/AGENTS.md#return-to-the-labs-index).

Before hardware work read the [current bench guide](labs/environment/BENCH.md) at `/workspace/miniMIDI-v2/labs/environment/BENCH.md`. Only the assigned operator may flash targets. Skip firmware backups and restores. Leave your build installed, silent and reflashable. **Delta uses the resident UART updater on P3 for every application change.** Preserve the probe firmware. Use the [read-only webcam procedure](labs/environment/WEBCAM.md#verify-a-visible-output) for visible checks.

| Work | Start here |
|---|---|
| Physical schematics, PCB layout, simulation and fabrication handoff | [Hardware Design](labs/hardware-design/BRIEF.md) |
| Safe startup, discovery, commissioning and firmware updates | [Stack Boot](labs/stack-boot/BRIEF.md) |
| Physical TDM, audio buffers and inter-board messages | [Audio Buffers](labs/audio-buffers/BRIEF.md) |
| Flash, SD, VFS and read-only USB snapshots | [Object Store](labs/object-store/BRIEF.md) |
| Probe, UART, diagnostics and visual verification | [Probe Hub](labs/probe-hub/BRIEF.md) |
| MIDI and audio connections, effect chains and Returns | [Patchbay](labs/patchbay/BRIEF.md) |
| Instruments, effects, programmable MIDI and mixed programs | [DSP-VM](labs/dsp-vm/BRIEF.md) |
| Recording, playback and musical timing | [Sequencer](labs/sequencer/BRIEF.md) |

The [ownership map](labs/ORCHESTRATION.md#proposed-ownership) covers surfaces, authoring and the other modules.
