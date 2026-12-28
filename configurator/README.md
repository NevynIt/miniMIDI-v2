# miniMIDI Configurator

[Hardware Designer implementation plan](PLAN.md) · [Decisions](docs/adr/)

The configurator helps a musician turn available hardware into a device they can play without a computer. Start with a blank design, a standard target or a saved profile. The first implementation milestone is the Hardware Designer. These preparation notes record proposals for discussion. They do not change the running system.

## From parts to music

1. Describe the boards, devices and connections, including fixed wiring. Ask for suggestions where the wiring is open. Save a reusable hardware design even without the device.
2. Choose a firmware profile for that hardware. Decide how processors, shared buffers, arithmetic, clocks and communication links will work. The engine advances time for the tracks together. Musical position is a separate concern.
3. Choose the installed module catalogue. Installing a module makes it available. A rack determines which instances run.
4. Compare the design with the connected device. Explain what was detected, tested or left for the user to confirm. Prepare compatible packages and install what is needed.
5. Select a rack or another saved setup. Preserve the user's designs and musical data when changing setups.

## Design question for the first conversation

Can the same device become a different instrument by choosing an entry from an SD card? Jill wants hundreds of entries and the freedom to combine a firmware configuration, modules, racks and assets. A selection might reuse the installed system, load code into RAM, restart, or require replacing application flash. Do not equate selecting an entry with permission to erase flash.

Consider a device that has only flash, one with an optional SD card and one that needs a card to run a particular setup. Identify how the device reaches the card before it loads a new setup and how the user returns to a working configuration after a missing card, incompatible package or interrupted installation. Separate user data from replaceable software. The exact policies are open.

## First implementation milestone after discussion

Design a Pico or RP2350 system with an OLED, SPI SD and audio DAC. Lock existing wiring, request assignments, understand a conflict and resolve it. Save and reopen the same design. Check a virtual target without GPIOs and a two-processor TDM design before fixing the model. Display unresolved resources honestly. Defer allocation choices that depend on the firmware. Provide an ordinary Labs entry when a working application exists.

## How we work

The primary [ledger](../labs/orchestration/rounds/PLAN.md) assigns the rounds in [rounds.json](rounds.json). The coordinator verifies evidence and integrates work. Preserve lessons in focused regression cases. Use separate review of assumptions before implementation and independent replay of saved designs and failure cases after implementation. Preparation is offline. No hardware, deployment, maintained API changes or publication during this stage.

Use Grill with Docs by voice. Ask one short question, recommend an answer and wait. Begin with the user's workflow and the meaning of selecting a saved setup. Return to compatibility, recovery and hardware design in later conversations. Record only settled decisions and agreed terms. Keep proposals separate.

## Starting evidence

- [One miniMIDI experience](../docs/one-minimidi.md)
- [Firmware architecture](../firmware/architecture/README.md), especially storage, bootstrapping and deployment
- [Existing capabilities and experiments](../firmware/inventory/README.md)
- [Original hardware inventory](../hardware/inventory.md)
