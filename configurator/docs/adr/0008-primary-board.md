# Choose the target first

The selected target determines how the Hardware Designer describes devices. The four configuration levels can be shared across platforms. The physical architecture depends on the target.

## Microcontroller systems

A new hardware design starts by identifying the primary board, even for a multi-board system. Add other boards and peripherals after that choice. A saved hardware profile retains the choice.

The primary board communicates with the configurator and configures the other boards in the system.

The primary board generates the shared audio clock in both standard and custom hardware designs. For TDM it drives BCLK and frame sync. Other boards follow these signals. A single clock ownership rule keeps synchronization code and configuration simpler. The Hardware Designer should flag conflicting clock drivers.

The [miniMIDI v2 Base](../../../docs/product-guide/miniMIDI-v2.md#audio-clocks-and-time-slots) is the reference for this rule. Its pin assignments are board-specific.

The Hardware Designer describes physical variants of the existing miniMIDI v2 architecture. Reuse its roles and constraints before introducing design choices. The [Base assigns TDM transmission slots](../../../docs/firmware-research/08-tdm-peer-transport.md) and can delegate local processor startup as in the [Compute design](../../../hardware/compute/README.md). A custom board need not reproduce the physical stack connectors.

A WeAct RP2350B design can implement a subset of the Base capabilities. Apply only the constraints for the interfaces present.

## Operating systems and browsers

On Linux (including Pi Zero), Android, Windows and the browser, describe devices through the interfaces available on that platform. Do not require a Base, a board discovery tree, a Base-driven audio clock or a physical I²S or TDM buffer layout. A particular platform may expose additional hardware interfaces. Keep the logical processing model distinct from the mechanisms used to exchange data with devices.

## Which choices to offer

Both designers should offer a choice only when the target supports it and the user has a meaningful trade-off to make. Use the target's established behavior elsewhere. For example, assess arithmetic options against the processor, available memory and workload. This decision does not prescribe a numeric format for every device in a family.
