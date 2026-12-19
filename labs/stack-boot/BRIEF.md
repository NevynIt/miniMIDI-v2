# Stack Boot

**[RP2350 target and planned 8 MiB PSRAM](../orchestration/rounds/TARGET.md)** · Detect the actual board and available external memory before allocation. Test the expanded and absent-PSRAM cases and report the two memory budgets separately.

Bring a miniMIDI stack from reset to a verified, playable configuration. Make every decision observable, including why a module stayed silent and how the operator can recover. Follow [shared guidance](../AGENTS.md). Work in `/workspace/labs/stack-boot/labs/stack-boot` on `labs/stack-boot`, port **8102**.

## Start with the existing hardware

Read the [board profiles and boot sequence](../../docs/firmware-research/05-hardware-and-processing-nodes.md), [discovery tree](../../docs/product-guide/assets/i2c-tree.svg), [transport proposal](../../docs/firmware-research/08-tdm-peer-transport.md) and corresponding schematics in [hardware](../../hardware/). Compare startup in `/reference/miniMIDI` and recovery in `/reference/gridpico`. Keep the [three-board bench](../probe-hub/docs/bench-build.md) distinct from a production stack. Bench role straps alone cannot identify a device for programming.

## Experiment

1. **Safe startup.** Trace reset cause, board profile selection, power qualification, watchdog progress and early diagnostics. Keep audio muted and shared drivers released until the relevant checks pass. Demonstrate standalone operation and degraded operation with a missing or faulty peripheral.
2. **Discovery and identity.** Select and close I²C branches, walk all heights including gaps and handle repeated addresses, timeouts and stuck branches. Validate descriptor version, module type, revision and serial. Show physical location, device identity and logical role separately. Resolve moves, replacements, blanks and duplicates without silently rebinding a patch.
3. **Resource allocation.** Build a complete plan before applying it. Account for power, pins, buses, clocks, PIO state machines and instruction space, DMA, IRQs, memory and TDM writers. Report conflicts with the affected modules and resources. Safe local services should remain available where possible.
4. **Commissioning.** Stage assignments, verify peer readback and readiness, establish a common epoch and agree when to arm. Check clock lock and a silent frame before enabling output. Exercise partial startup, stale acknowledgements, clock loss and independent peer resets. A returning peer waits for a new assignment.
5. **Recovery and firmware updates.** Identify the intended target and compatible image, check integrity and authorization, stage within the actual flash budget, verify writes, trial boot and confirm health. Exercise interruption at each transition, incompatible versions, failed health checks and boot loops. Show rollback or an explicit rescue path when two images cannot fit. Preserve user data and document independent SWD or BOOTSEL recovery.

## Boundaries and evidence

Stack Boot owns policy, identity, assignment and activation. [Audio Buffers](../audio-buffers/BRIEF.md) owns physical TDM and runtime messages. Agree the resource requests, assignment and loss notifications. [Object Store](../object-store/BRIEF.md) owns storage and recovery of persisted data. Agree firmware reservations and metadata boundaries. [Probe Hub](../probe-hub/BRIEF.md) owns physical diagnostics and bench programming. Use simulated peers without waiting for any of these labs.

Show the discovered tree, identities, resource owners, boot timeline, rejection reasons and recovery decisions in the native tests and interactive workbench. Replay faults from reset through retry. Provide the two stock Pico demos with simulated neighbours and visible status over USB. Keep device programming and reset off HTTP. Report simulations and measurements separately. Real bench work requires an explicit [hardware assignment](../environment/USB.md).
