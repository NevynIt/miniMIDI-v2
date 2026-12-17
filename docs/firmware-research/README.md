# miniMIDI v2 firmware recommendation

For the concrete module identities and interactions, open the [firmware module atlas](../firmware-atlas.html#apc-base) or the [interface decisions and 15-scenario index](07-module-interface-decisions.md).

**Build a self-contained Base with typed connectors and addressed Session owners.** The Base owns global routes and transport. A Processing board owns the settings of its local synths and effects. Each surface owns its interaction state. Configured MCU boards use shared TDM for audio, MIDI, commands and status.

**Musical scope update.** [Patchbay, DSP-VM and the other owners](../../labs/ORCHESTRATION.md#proposed-ownership) share a typed port model. The event-list design below is an earlier comparison for the [common assembly experiment](../../labs/dsp-vm/SCOPE.md#can-one-vm-process-both-audio-and-midi).

**First goal.** Play a MIDI keyboard through a saved, programmable transpose and an eight-voice synth. Hear it through Audio and see the same route state on two independently configured surfaces. Provide a host fixture plus a bench recording and timing trace. The Base can do this without a Processing.

![A typed edit goes from a surface to Base session and acknowledged state returns. MIDI enters the Patchbay and timed events feed the synth and DSP on the audio core.](assets/typed-connectors.svg)

Put public types, lifecycle rules and test fixtures in one `firmware/contracts/` directory, following GridPico. Each arrow in the diagram is a specific typed call or value. A target wires these calls directly and adds fixed-capacity queues where execution contexts cross. One implementation agent gets one writable module directory and tests against the published contracts. [Project lineage](01-project-lineage.md) · [Contract and agent ownership map](06-contracts-and-agent-work.md)

## What the choices buy

| Decision | Start here | Alternative and trigger |
| --- | --- | --- |
| Module connection | **Typed contracts + target assembly.** Independently build and replace each module. | A universal message bus requires a second protocol and obscures allowed dependencies. Use a typed queue when a specific connection crosses cores. |
| Programmability | **Patchbay connections and DSP-VM programs for MIDI and audio.** Try a shared assembler and a versioned package. | Lua or Wasm gives richer behavior with a larger runtime and timing burden. Consider a separate control-rate language when a concrete patch needs more expression. |
| Scheduling | **Pico SDK/CMake, core 0 services, core 1 audio.** Keep storage and rendering on distinct paths. | Consider an RTOS when measured service deadlines or blocking drivers justify it. |
| Placement | **Base first, explicit Processing placement later.** The same patch names its logical inputs and outputs. | Distributing workloads from day one adds clock alignment, failure recovery and contention before the local path is proven. |

![The host compiles a patch and transfers it over SD or USB. The Base validates it and applies it at a quiet boundary. An explicit Save makes the active revision durable.](assets/patch-lifecycle.svg)

![Base and Processing use I²C during commissioning. Shared broadcast TDM carries PCM and messages in operation.](assets/processing-placement.svg)

## First three bench gates

| Gate | Demonstrate |
| --- | --- |
| **1. Route and observe** | RP2350 USB MIDI device, recovery and a portable Patchbay fixture. Two instances show the same committed edit. Test a flat-base profile with repeated I²C addresses and two independent RGB outputs. |
| **2. Play and save** | Base + Audio, 48 kHz, initial 64-frame blocks. Play held notes and sustain through transpose and an eight-voice synth with a biquad. Change the patch safely, reject a bad package, and recover the last saved patch after reset. Capture maximum render time and underruns under defined concurrent load. |
| **3. Add a node** | Commission a Processing board and run stereo PCM and addressed edits together on TDM. Verify readback from Processing, Base bypass and safe TX disable on fault. Then prove TRS MIDI events and guarded shared-lane handoff. |

RP2350A Arm, the block size and the eight-voice limit are starting targets. v2 timing, USB-host concurrency, codec arming and Processing communication need bench evidence. The [illustrated hardware guide](../product-guide/miniMIDI-v2.md) shows the boards and example stack.

## Research papers

1. [GridPico and the original Mini MIDI](01-project-lineage.md) — what was built, what was tested and what v2 can carry forward.
2. [MIDI and control surfaces](02-midi-and-surfaces.md) — TinyUSB, Web MIDI, APC Key, piano pedals, per-key lighting and release behavior.
3. [DSP and synthesizers](03-dsp-and-synth.md) — RP2040/RP2350 examples and libraries, source-reported benchmarks, and the proposed reference synth and codec test.
4. [Programmable patches](04-programmable-patches.md) — data plans and bytecode, native DSP, SD/flash, patch validation and recovery.
5. [Board profiles and Processing](05-hardware-and-processing-nodes.md) — boot, loops, discovery, pin allocation and the distributed audio proof.
6. [Typed connectors and agent isolation](06-contracts-and-agent-work.md) — interface semantics, module-sized assignments and write-scope enforcement.
7. [Module interfaces and scenario index](07-module-interface-decisions.md) — board-local typed Session ownership and all 15 scenarios.
8. [TDM peer transport](08-tdm-peer-transport.md) — 32-bit words, broadcast addressing, slot ownership, sequencing and bench tests.
9. [Button polling](09-button-polling.md) — selected I²C costs, logical simulations and OLED contention.
10. [From routed notes to instrument voices](10-voice-events.md) — proposed shared contract and a repeated-note test.
