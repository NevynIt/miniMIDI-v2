# A ready-to-play factory configuration for the miniMIDI Base

Ship the original Base with a standard firmware configuration that discovers supported expansion boards and exposes their functions without requiring the configurator. Use the same configuration model for optional additions and optimized replacements.

A firmware profile can provide for optional boards up to a declared capacity. Assign their logical audio channels deterministically. Order detected DAC boards by a deterministic traversal of physical slot and stack height, using the [Base position signals](../../../docs/product-guide/miniMIDI-v2.md#height-becomes-an-address). The first DAC in that order provides the first logical output, the second provides the second, and so on. Swapping two equivalent DACs between occupied positions 1A and 1B leaves the output assignments at those positions unchanged. Board identity and response speed do not determine the order. At each startup, number only the DACs present, without gaps. If the first DAC is removed, the former second DAC becomes the first output. No previous inventory is required.

Three or four codecs illustrate the desired flexibility. They are not verified simultaneous capacities. Validate [shared codec framing and output enables](../../../docs/firmware-research/08-tdm-peer-transport.md) separately from discovery.

For the original Base, the configurator defines the supported expansion options independently of which boards are fitted at a given startup. This lets one installed configuration serve several physical arrangements. Other targets need not implement this discovery model.

The module EEPROM describes the board type. There is no per-board serial number for discovery. The Base distinguishes boards of the same type by their physical positions in the current assembly.

At startup, inventory the available external audio and MIDI connections, including local boards, the USB device connection to a computer and peripherals attached to the USB host. Assign compact logical numbers in an order the user can predict from the connected system, independent of discovery timing. The mapping can change when the connected hardware changes.

Illustrative audio output map only: local DAC outputs 0–3, computer outputs 4–5 and USB audio interface outputs 6–7. This does not fix category priority, codec capacity or channel counts.

Freeze the audio channel map after startup. A new USB audio interface connected later contributes no channels until the next startup. Disconnecting an interface makes its channels unavailable without releasing their numbers or changing other routes. Reconnecting that interface restores its original channels. Rebuild the compact map at the next startup. The matching rule for reconnection and the policy for USB MIDI remain open.
