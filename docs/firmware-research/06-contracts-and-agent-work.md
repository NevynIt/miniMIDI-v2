# Typed connectors and one writable module per agent

[Firmware recommendation](README.md)

The [initial module briefs](../../firmware/module-briefs.md) give each module and tool its own implementation assignment. The [module directory](../firmware-atlas.html#modules) gives the concrete identities and port directions. The [scenario index](07-module-interface-decisions.md) links the modules to 15 worked interactions.

**Finding.** Make the connector a small, centrally owned directory of typed contracts. Give each implementation exactly one entry directory, a separately buildable CMake target and a fake for each required port. The target's composition code constructs objects and connects them directly. Every module can be written and checked in isolation, while integration still verifies real scheduling and hardware resource use.

```mermaid
flowchart LR
  contract["contracts/ • public types, lifecycle, budgets, fixtures"]
  button["buttons/ • read and debounce"]
  surface["panel_surface/ • map buttons to intent"]
  session["session/ • validate and commit"]
  assembly["targets/ • construct and wire"]
  button -->|"ButtonEdge"| surface
  surface -->|"SetRoute / SetParameter"| session
  session -->|"SurfaceSnapshot"| surface
  button -.-> contract
  surface -.-> contract
  session -.-> contract
  assembly -->|"wires instances"| button
  assembly -->|"wires instances"| surface
  assembly -->|"wires instances"| session
```

Solid arrows show typed calls or values between explicit peers. Dotted arrows show compile-time dependencies. A transport queue uses the same value contract where timing contexts require one. A `SetRoute` goes to the session handler for that operation. A MIDI event goes to the Patchbay. A pixel frame goes to a particular output instance. Each contract defines a small vocabulary for its domain.

## What goes in a connector

| Contract family | V1 example | Semantics to settle before the module goes out |
| --- | --- | --- |
| Musical input and output | `MidiEvent`, `MidiSource`, `MidiSink`, `EndpointId` | Units for timestamps, source identity and attachment generation, bounded payload and SysEx representation, FIFO order, overflow, detach and release policy. |
| Session and surfaces | `setRouteEnabled(RouteAddr, bool)`, `setSynthParameter(SynthAddr, SynthParam, Value)`, `setEffectParameter(EffectAddr, EffectParam, Value)` | Address the owner node and typed local target. Define units, accepted and applied revisions, rejection codes and typed readback. |
| Board/peripheral | `SelectedI2cDevice`, `ButtonEdge`, `PixelFrame`, `AudioPort` | Instance config, pin and bus leases, ownership of queued buffers, max transfer, cancellation and safe stop. |
| Audio processing | `prepare(AudioSpec, Arena)`, `render(BlockView, TimedEvents)`, `reset()` | Audio format, frame and channel count, aliasing rules, scratch size, sample offsets, maximum work and lifecycle. |
| Project and node | `PreparedPatch`, `ProjectStore`, `NodeCapabilities`, `NodeAssignment` | Stable IDs, compatibility and range checks, storage versus Apply, activation epoch, disconnect and rollback. Disk and board-to-board encoding live at the relevant adapter. |

Keep the contracts free of Pico SDK headers for host builds wherever possible. Use fixed-size values, spans with explicit ownership, and typed interfaces or function tables with opaque context. C++ modules can use private classes with instance-owned state. An instance may receive several typed ports. There is no common command envelope or required module inheritance hierarchy. Instance-specific state never goes in a shared singleton. Tier the design by need and publish only contracts exercised by the current handoff.

**State belongs to the domain and board that change it.** Base Session serializes edits to global routes and transport. Processing Session serializes edits to its synths, effects and any local Patchbay. The Patchbay owns public connections, chain order and delayed Returns. Programs remember notes they generated. A cable holds no note history. Audio owns oscillator phase and filter histories on the render core. A surface retains its page, focus, blink phase or unsent edit and redraws from owner-acknowledged state. A key strip can subscribe to physical key activity or sounding-note state.

## Candidate implementation ownership

One row means one directory and one implementation handoff. Implement them in waves as the product needs them. Each implementation module uses `firmware/modules/<module>/`. The two shared directories at the bottom have separate owners.

| Directory | Owned work | First independent proof |
| --- | --- | --- |
| `boot` | Safe startup, recovery policy and readiness transitions | Inject an initialization failure and recover with safe outputs. |
| `runtime` | Cooperative service loop, audio-core wake path and health gates | Simulated time test for bounded service and a missed-render fault. |
| `stack_i2c` | Mux operations, discovery and selected transactions | Two repeated device addresses, a missing height and a stuck selected branch. |
| `buttons` | Expander scan, debounce and button positions | Two independently configured panels with no cross-talk or lost release. |
| `oled` | Dirty-region display writes | Independent instances and bounded refresh handoff under button activity. |
| `pixels` | Shared WS2812 stream driver for matrix and strip | Two pin assignments, correct ordering, leased resources and a bounded frame queue. |
| `panel_surface` | Physical buttons, command mapping and visual projections | Same route edited through two separate panels. |
| `usb_device` | Native MIDI device and its CDC diagnostic service | Enumerate, route and recover over the native port. |
| `usb_host` | PIO host adapters and generation-safe detach | The pinned APC profile and a second instrument, detach while playing. |
| `apc_surface` | Akai profile, intent map and LED feedback | mk2 keybed/panel isolation and replayable feedback trace. |
| `patchbay` | Patchbay for MIDI and audio ports, chains and Returns across [current connections](../../labs/patchbay/docs/adr/0002-separate-patching-from-processing.md) | Fan-out, zero MIDI generated by a route edit, no replay on reconnect. |
| `dsp_vm` | [DSP-VM](../../labs/dsp-vm/BRIEF.md) program state, audio, ordered MIDI and mixed processing | Compare audio and message output with independent reference fixtures before and after decoding. |
| `session` | Board-local domain edits, revisions and projections | Base and Processing own distinct state. Accept only valid addressed edits and keep the last acknowledged state through a rejection. |
| `codec_config` | Audio register setup, reset, muting and output arming | Expected ordered transactions and loopback on a real Audio. |
| `audio_tdm` | TDM frame timing, DMA, physical slot ownership and fail-safe TX | Correct PCM16 and message halves, no underruns or writer contention under defined load. |
| `audio_graph` | Native block schedule, scratch reuse and revision swap | Reproducible block fixture with scratch bounds and a missed deadline trace. |
| `reference_synth` | Fixed-voice oscillator and envelope engine | MIDI on/off, sample offset and voice-limit test. |
| `biquad` | First independent effect operator and parameter smoothing | Known impulse response and stability at admitted parameter limits. |
| `patch_loader` | Bounded package decode, validation and staging | Bad version, size or bytecode leaves the last plan active. |
| `flash_store` | Durable patch slots and recovery | Cut or simulate power at each commit stage and recover a valid revision. |
| `sd_store` | Patch import/export and bounded file-access primitives | Missing media, corrupt package and card removal during staging. |
| `stack_setup` | Node identity and slot/epoch commissioning | Discover and stage a verifiable Processing assignment while transmitters stay silent. |
| `tdm_packets` | Bounded framing and dispatch for broadcast MIDI, commands and status | Correct CRC and ordering, addressed dispatch, and measured concurrent MIDI/control capacity. |
| `serial_midi` | TRS MIDI UART/PIO parser, transmit queues and normalized TDM events | Exercise several inputs and outputs, realtime interleave and sustain under load. |
| `cv_gate` | Eurorack CV and gate channel calibration, edge capture and scheduled outputs | Check pitch and gate through the standalone USB profile, then qualify the stacked link. |
| `transport`, `sequencer`, `recorder` | Three later work packages. Musical clock, event patterns, and local audio capture respectively. | Tempo/phase transition, MIDI playback into the same Patchbay, and sustained SD capture with observable drops. |
| `firmware/contracts/` | Shared connector declarations, contract fixtures and compatibility policy | Agree and publish a minimal contract before issuing a module assignment. |
| `firmware/targets/` | Target CMake graph, profile pin tables, resource assignment and object wiring | A host rig and actual UF2 of the same feature slice. |

Web MIDI/browser mapping can be a separate application with its own owner. The firmware-facing integration is the MIDI adapter and the selected typed surface mapping. Additional piano shortcuts can live in a separate surface after the core MIDI note and pedal behavior works. Reuse an existing module target when the circuit and semantic contract match, as with the strip and matrix output. Inject orientation and note-to-pixel maps outside the stream driver.

## Enforce the write boundary

1. **Contract owner releases the assignment.** Pin the dependency versions and public contracts. Specify context, resource budget, scope, expected failure cases and acceptance fixture. Agents can read that shared material.
2. **Give one agent one writable source directory.** Put the module in an isolated checkout or mounted view. Mount its frozen inputs read-only and make only its module directory writable. Keep temporary build output in a separate writable scratch directory. A Git worktree gives branch separation. Pair it with a restricted workspace or mount to enforce write scope. The integrator owns target assembly and CI.
3. **Prove the module builds without peer implementations.** Build it against contract fakes and its explicitly approved SDK/vendor dependency. Review the real include/dependency and link graph. Give reviewers a deterministic test plus memory and timing results relevant to the module. Integration tests exercise actual peers.
4. **Gate the merge.** CI checks changed and deleted paths, including both sides of renames, against the assigned module. It runs the isolated target and the applicable composed profile. Contract changes go to the contract owner with a test and revised compatibility notes, then the agent consumes the new version in a later assignment.

This keeps GridPico's public-contract and assembly ownership while adding write-scope enforcement. Zephyr's devicetree is relevant precedent for separating wiring declarations from drivers. Pico SDK and typed board profile data offer a smaller starting point for the three Base revisions. [GridPico coordination](https://github.com/NevynIt/gridpico/blob/main/AGENT_TEAM_COORDINATION.md) · [GridPico API ownership](https://github.com/NevynIt/gridpico/blob/main/api/README.md) · [Zephyr devicetree](https://docs.zephyrproject.org/latest/build/dts/index.html) · [Pico SDK build model](https://github.com/raspberrypi/pico-sdk)
