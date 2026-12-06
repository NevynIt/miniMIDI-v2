# Target assembly

The integration owner composes the firmware modules from the approved contracts. This work owns board profiles, resource and port wiring, build targets and the integration fixtures.

Start with a host target and an RP2350 USB-only target that share USB Device, MIDI Router and Session behavior. Show the same route trace and a fresh endpoint generation after detach. Add a minimal Base stack profile next with selected I²C discovery and one Audio board.

Publish a target's GPIO, PIO/DMA, queue and memory budgets with its wiring diagram. Admit each module against its own fixture before composing the full profile. For TDM profiles, verify the physical writer plan and safe output state before enabling the multi-board scenarios.

[Module briefs](../module-briefs.md) · [Hardware profiles](../../docs/firmware-research/05-hardware-and-processing-nodes.md)
