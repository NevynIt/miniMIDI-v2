# Choose the primary board first

A new hardware design starts by identifying the primary board, even for a multi-board system. Add other boards and peripherals after that choice. A saved hardware profile retains the choice.

The primary board communicates with the configurator and configures the other boards in the system.

The primary board generates the shared audio clock in both standard and custom hardware designs. For TDM it drives BCLK and frame sync. Other boards follow these signals. A single clock ownership rule keeps synchronization code and configuration simpler. The Hardware Designer should flag conflicting clock drivers.

The [miniMIDI v2 Base](../../../docs/product-guide/miniMIDI-v2.md#audio-clocks-and-time-slots) is the reference for this rule. Its pin assignments are board-specific.

The Hardware Designer describes physical variants of the existing miniMIDI v2 architecture. Reuse its roles and constraints before introducing design choices. The [Base assigns TDM transmission slots](../../../docs/firmware-research/08-tdm-peer-transport.md) and can delegate local processor startup as in the [Compute design](../../../hardware/compute/README.md). A custom board need not reproduce the physical stack connectors.
