# Start with a general-purpose instrument

Jill wants the first firmware profile to give players a usable instrument across targets. Give each supported board a known pin map and an explicit set of services. Start with a general-purpose instrument and specialize it later by fixing choices or removing unused capabilities.

## What may change

The [hardware design](0008-primary-board.md) describes the board, connectors, wiring and supported switch states. The [firmware profile](0017-resource-allocation.md) declares the hardware it requires, what it can ignore and how it can use additional capacity. The rack chooses musical modules and their connections. These distinctions apply equally to a single processor and to a stack.

- **Required.** A design that relies on two Compute boards cannot start with one. The same applies to a required codec, USB path or SD library. Explain what is missing and retain [recovery access](0002-card-independent-recovery.md). Do not try to invent another allocation at boot.
- **Optional.** An OLED used only to display a selected sound can be absent if the controls still work. Including a USB driver makes that service available. The profile separately specifies whether it needs a particular device.
- **Expandable.** A general-purpose instrument can already play with its required hardware. An expansion increases a named capacity within [declared limits](0010-factory-discovery.md). For example, an extra Compute board could supply more voices for the same instruments. A different profile might use it for effects. Each profile specifies [what one board adds](0021-expansion-capabilities.md) in advance.

A fixed set of boards can still host [dynamic module slots](0004-dynamic-module-slots.md). The firmware can make a library available in flash and load additional sounds and banks from SD. A profile relying entirely on SD requires the card. The number of selectable parts, the size of the library and the number of simultaneous voices are independent.

## Playing without a screen

Use stable positions for sound selection so a player can learn the controls by touch. An OLED or browser can show the name. Preserve the same choices across the [control surfaces](../../../docs/one-minimidi.md#shared-requirements). Jill cited the Circuit Tracks bank workflow as inspiration for the APC Key and Launchpad.

A folder with an index mapping positions to sound references, names and colours is a proposal. So are the first profile's exact slot count, the split between single and multiple processor versions, and board-to-board USB audio. Test those ideas separately.
