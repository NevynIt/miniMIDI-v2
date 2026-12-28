# Save unfinished hardware designs

The Hardware Designer lets users save an incomplete project and reopen it later to continue designing. Preserve the selected target, components, connections and unresolved choices. Saving does not imply the hardware is ready to configure.

Boards and peripherals use the same catalogue profile format. A component profile declares required interfaces and constraints, including any fixed I²C address. Start with the primary target, add components, then work through their connections with the configurator. A draft can be saved at any point.

Test the assembled device against the design to see what the hardware can actually identify. Distinguish automatic detection from functional checks and user confirmation. Save the resulting hardware configuration directly on the device or export it as a file for later loading. Keeping a configuration on the device requires suitable persistent storage.
