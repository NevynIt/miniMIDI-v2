# Save unfinished hardware designs

The Hardware Designer lets users save an incomplete project and reopen it later to continue designing. Preserve the selected target, components, connections and unresolved choices. Saving does not imply the hardware is ready to configure.

Boards and peripherals use the same catalogue profile format. A component profile declares required interfaces and constraints, including any fixed I²C address. Start with the primary target, add components, then work through their connections with the configurator. A draft can be saved at any point.

Test the assembled device against the design to see what the hardware can actually identify. Distinguish automatic detection from functional checks and user confirmation. Save the resulting hardware configuration directly on the device or export it as a file for later loading. Keeping a configuration on the device requires suitable persistent storage.

Users can save a group of connected components for reuse in other designs. Preserve the internal connections. On the [miniMIDI stack](../../../docs/product-guide/miniMIDI-v2.md#height-becomes-an-address), distinguish the reusable assembly from its placement on a particular Base. Bay or face and height affect discovery. How the designer presents placement remains open.

## Verify declared wiring

For a custom design, the user identifies the board, connected components and actual pin assignments. The configurator checks that description for conflicts before testing the declared connections. Connecting a board does not authorize exploratory signals on unknown pins. A proposed connection alone is not evidence that the user wired it. If a test lacks the required wiring information, ask for it or leave that connection unverified. Keep automatic discovery on the original Base within its defined discovery interfaces.

Show each connection as planned, physically connected, verified or verification failed. Users can assemble and verify one component at a time. Marking a wire as connected records the user’s declaration, independently of any test result.

Before the final firmware has been defined, the configurator can prepare small diagnostic programs for supported boards and run them temporarily in RAM without writing flash. Each diagnostic follows the same declared-wiring restrictions.

If a component fails verification, the user may continue firmware design with that component temporarily disabled. Keep the failed result visible and preserve the declared wiring.
