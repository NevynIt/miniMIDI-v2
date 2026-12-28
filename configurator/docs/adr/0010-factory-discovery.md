# A ready-to-play factory configuration for the miniMIDI Base

Ship the original Base with a standard firmware configuration that discovers supported expansion boards and exposes their functions without requiring the configurator. Use the same configuration model for optional additions and optimized replacements.

A firmware profile can provide for optional boards up to a declared capacity. Assign their logical audio channels deterministically. Order detected DAC boards by a deterministic traversal of physical slot and stack height, using the [Base position signals](../../../docs/product-guide/miniMIDI-v2.md#height-becomes-an-address). The first DAC in that order provides the first logical output, the second provides the second, and so on. Swapping two equivalent DACs between occupied positions 1A and 1B leaves the output assignments at those positions unchanged. Board identity and response speed do not determine the order. At each startup, number only the DACs present, without gaps. If the first DAC is removed, the former second DAC becomes the first output. No previous inventory is required.

Three or four codecs illustrate the desired flexibility. They are not verified simultaneous capacities. Validate [shared codec framing and output enables](../../../docs/firmware-research/08-tdm-peer-transport.md) separately from discovery.

For the original Base, the configurator defines the supported expansion options independently of which boards are fitted at a given startup. This lets one installed configuration serve several physical arrangements. Other targets need not implement this discovery model.

The module EEPROM describes the board type. There is no per-board serial number for discovery. The Base distinguishes boards of the same type by their physical positions in the current assembly.

At startup, inventory the available external audio and MIDI connections, including local boards, the USB device connection to a computer and peripherals attached to the USB host. Assign compact logical numbers in an order the user can predict from the connected system, independent of discovery timing. The mapping can change when the connected hardware changes.

Illustrative audio output map only: local DAC outputs 0–3, computer outputs 4–5 and USB audio interface outputs 6–7. This does not fix category priority, codec capacity or channel counts.

## Discovery and user mappings

Keep the audio and MIDI maps stable between startup and explicit user commands. New USB devices wait for the next startup or hardware rescan. Disconnection reserves the missing channels without changing other routes. Reconnecting the same device restores those channels.

Provide separate commands to rescan all hardware and to reassign logical channels, including swapping two assignments. The player can save and recall a custom mapping with device identification information, particularly for USB. With unchanged hardware, a computer-facing USB audio output assigned to logical channel 1 must return to channel 1 when that mapping is recalled. Explicitly saved mappings are distinct from the default compact discovery order. Store custom mappings on SD for complete hardware combinations, not as preferences for individual devices. At startup or explicit rescan, automatically apply the saved map for the matching combination. If no unambiguous match exists, use compact default numbering. Never combine partial matches. Without SD, changing assignments must not trigger automatic flash writes.

Without SD, keep mapping changes in RAM for the current session. Write the current mapping to flash only on an explicit user save command.
