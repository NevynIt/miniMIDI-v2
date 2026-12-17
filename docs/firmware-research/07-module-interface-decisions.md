# Firmware module boundaries and the 15-scenario index

The [firmware module atlas](../firmware-atlas.html#apc-base) is the implementation design reference. Its [module directory](../firmware-atlas.html#modules) gives the proposed identity, placement, state ownership, control interface, inputs and outputs for **32 firmware modules and two computer tools**. Every scenario has a **Connections** view with directed ports and a **Sequence** view with lifelines and ordered interactions. Open the HTML in a browser to use the views locally.

Discovery owns hardware identity and inventory. Resource Plan grants leases from the board profile and inventory. Stack Setup commissions MCU nodes. TDM I/O handles the wire and TDM Packets handles message framing. Target assembly wires peers explicitly. [Ownership and contracts](06-contracts-and-agent-work.md) · [Board research](05-hardware-and-processing-nodes.md)

## Musical modules under review

The [Patchbay](../../labs/patchbay/BRIEF.md) (`patchbay`) connects public MIDI and audio ports and orders effects. [DSP-VM](../../labs/dsp-vm/BRIEF.md) (`dsp_vm`) covers audio, [MIDI](../../labs/dsp-vm/SCOPE.md#midi-signal-processing) and mixed programs. The [public signal ports](../../labs/orchestration/GRAPH.md#read-the-ports) determine where a program fits. The Audio Graph runs the prepared audio work. How much of the existing assembler and runtime can serve all three workloads remains under investigation.

## What goes through each port

| Port family | Proposed semantics |
| --- | --- |
| **MIDI** | A `MidiEvent` carries a logical endpoint, attachment generation, receive time, message kind and payload. Keep the APC keybed, panel input and panel feedback on explicit ports. A note comes from a musical source and a synth generates the audio. Serial MIDI runs on the TRS MIDI board, whose current Type A TRS design takes DIN gear through an adapter. It sends normalized events to the Base Patchbay on TDM. |
| **Surface control** | A surface receives explicit operations such as `SetRouteEnabled` and `SetSynthParameter`, with typed readback. The target identifies the owner node. A request carries an intent ID and may carry an expected domain revision. A synth setting appears in the owner’s readback after the local Audio Graph reports application. |
| **Driver I/O** | Inputs come with a target-issued lease, such as a selected I²C path or a GPIO/PIO/DMA assignment. Multiple instances use the same driver code and have separate queues and mutable state. A surface can change a display frame. The board profile controls which physical resources the frame can use. |
| **Across cores** | Service-to-audio links carry bounded values such as `TimedVoiceEvent`, parameter updates and a prepared-plan activation. Audio-to-service links carry acknowledgements and bounded projections. Borrowed audio blocks stay in their render call unless an explicit buffer ownership transfer is part of the connector. |
| **Across boards** | Configured CPU boards broadcast in assigned TDM slots. A 32-bit word carries a PCM16 sample and a 16-bit message fragment in the initial profile. TDM Packets maps registered kinds to the owning typed input. I²C handles discovery, commissioning and local peripherals. [TDM protocol](08-tdm-peer-transport.md) |
| **Persistence** | `PreparedPatch`, the applied revision and the durable generation are different states. SD import stages owned bytes. Apply waits for a quiet handoff. Save names the applied revision and requires a durable Flash Store acknowledgement. |

### The APC connector

`APC Key → USB Host → Patchbay → APC Controller` is the panel path. The example maps gestures to typed route or synth edits and emits LED feedback on the panel output. An [independent surface configuration](../../labs/orchestration/PLAY.md#change-only-what-you-choose) can instead send a CC. Changing the synth alone leaves the surface map in place. The keybed travels separately through the Patchbay to a synth instrument. The Audio Graph schedules the render and the synth owns the voices and makes the audio. On Processing, local cutoff edits go directly to Processing Session. A route pad addressing the Base goes through TDM to Base Session, which commits the edit and returns its readback. [APC on Base](../firmware-atlas.html#apc-base) · [APC on Processing](../firmware-atlas.html#apc-processing) · [GridPico and device evidence](02-midi-and-surfaces.md)

### Typed sessions and addresses

| Domain | Example target and operation | Authority |
| --- | --- | --- |
| Routing | `RouteAddr{node: Base, route: MainKeys}` · `SetRouteEnabled(addr, true)` | Base for stack routes. A Processing board with a local Patchbay can own local routes. |
| Synth | `SynthAddr{node: Processing, synth: Lead}` · `SetSynthParameter(addr, SynthParam::Cutoff, value)` | Processing Session for that instrument. The local synth owns voice state. |
| DSP | `EffectAddr{node: Processing, effect: ReturnFilter}` · `SetEffectParameter(addr, BiquadParam::Q, value)` | Processing Session and its local Audio Graph. The effect owns filter history. |
| Transport / recording | `TransportAddr{node: Base}` or `RecorderAddr{node: Processing, recorder: Take}` | The named domain owner publishes its own revision and result. |

Use the same Session implementation on Base and Processing, instantiated with the domains that exist on that board. Central contract headers can expose `route_control`, `synth_control`, `effect_control` and `transport_control` interfaces with explicit IDs, units, accepted ranges and typed readback. A remote UI can cache each owner’s projection with `(node, domain, revision)`. Local writes use the same domain contracts as typed TDM requests. The addressing scheme selects an owner and a typed target, with no arbitrary string/value session namespace.

The Base Patchbay owns the stack route table in the first profile. Instantiate a Patchbay on Processing when that board hosts its own controller, connects a local MSP split or transpose program or can run as an instrument on its own. A Processing board dedicated to effects needs its Session, DSP graph and typed endpoints. TRS MIDI can publish ports and transmit addressed events without its own Patchbay. A local THRU profile can reserve an output locally, with explicit ownership to avoid forwarding the same note twice.

## Scenario index

| Use case | Wiring | Time sequence |
| --- | --- | --- |
| 01 · APC controls routes and synths | [Connections](../firmware-atlas.html#apc-base/connections) | [Sequence](../firmware-atlas.html#apc-base/sequence) |
| 02 · APC plugged into Processing | [Connections](../firmware-atlas.html#apc-processing/connections) | [Sequence](../firmware-atlas.html#apc-processing/sequence) |
| 03 · DIN piano, sustain and Base synth | [Connections](../firmware-atlas.html#piano-sustain/connections) | [Sequence](../firmware-atlas.html#piano-sustain/sequence) |
| 04 · Two independent key-light views | [Connections](../firmware-atlas.html#key-lights/connections) | [Sequence](../firmware-atlas.html#key-lights/sequence) |
| 05 · Two button banks and OLEDs | [Connections](../firmware-atlas.html#dual-panels/connections) | [Sequence](../firmware-atlas.html#dual-panels/sequence) |
| 06 · Browser reconnect and parameter edit | [Connections](../firmware-atlas.html#web-midi/connections) | [Sequence](../firmware-atlas.html#web-midi/sequence) |
| 07 · Split and transpose MIDI to two outputs | [Connections](../firmware-atlas.html#midi-split/connections) | [Sequence](../firmware-atlas.html#midi-split/sequence) |
| 08 · Boot safely and discover a stack | [Connections](../firmware-atlas.html#cold-boot/connections) | [Sequence](../firmware-atlas.html#cold-boot/sequence) |
| 09 · Compile, import and reject a bad patch | [Connections](../firmware-atlas.html#import-patch/connections) | [Sequence](../firmware-atlas.html#import-patch/sequence) |
| 10 · Apply a patch while a key is held | [Connections](../firmware-atlas.html#apply-patch/connections) | [Sequence](../firmware-atlas.html#apply-patch/sequence) |
| 11 · Save and recover after interrupted flash | [Connections](../firmware-atlas.html#save-recovery/connections) | [Sequence](../firmware-atlas.html#save-recovery/sequence) |
| 12 · Clocked pattern playback and Stop | [Connections](../firmware-atlas.html#sequencer-clock/connections) | [Sequence](../firmware-atlas.html#sequencer-clock/sequence) |
| 13 · Run a stereo effect on Processing | [Connections](../firmware-atlas.html#remote-effect/connections) | [Sequence](../firmware-atlas.html#remote-effect/sequence) |
| 14 · Disconnect, release and rebind | [Connections](../firmware-atlas.html#detach-cleanup/connections) | [Sequence](../firmware-atlas.html#detach-cleanup/sequence) |
| 15 · Record a performance to microSD | [Connections](../firmware-atlas.html#record-to-sd/connections) | [Sequence](../firmware-atlas.html#record-to-sd/sequence) |

The diagrams specify proposed behavior. Qualify TDM clock and slot alignment, driver handoffs and reset, message latency, and audio under concurrent traffic. [TDM bench plan](08-tdm-peer-transport.md) · [Button polling model](09-button-polling.md)
