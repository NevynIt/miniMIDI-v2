# Firmware

## Consolidated architecture

Start with the **[Consolidated Firmware Architecture](architecture/README.md)** for the current design baseline of 27 December 2026: browser-side planning/linking, a small resident kernel, native engine/custom modules, shared SRAM/PSRAM/flash arenas, asynchronous services and SWD-deployed coprocessors. It includes progressive reading paths, diagrams, source references and an **[interactive HTML explorer](architecture/explorer.html)**. Download/open the HTML to run it; GitHub's file viewer shows its source.

This is the intended architecture, not a claim that the existing firmware already implements every contract. The earlier briefs and experiments below remain historical context and implementation evidence.

The current [module execution and timing contracts](architecture/08-module-execution-and-timing.md) define five software families, Per Block and Round Robin jobs, bounded callable entries, per-core timing admission, SRAM-only Per Block execution and block-level routing. The [57-unit binary package plan](inventory/07-binary-module-plan.md) maps all 90 logical capabilities. Earlier briefs are implementation evidence, not competing current architecture.

## Capability inventory and platform coverage

The **[firmware capability inventory](inventory/README.md)** maps physical and virtual HAL endpoints, all board/host profiles, portable/native modules, their configurations, dependencies and prior evidence. It is the basis for the subsequent PC-first development plan, not an ordered roadmap or a completed-driver claim.

## Existing briefs, experiments and hardware guides

The [initial module briefs](module-briefs.md) give each firmware module and computer tool an owned directory, interface, first implementation slice and acceptance fixture.

The [firmware module atlas](../docs/firmware-atlas.html#apc-base) lists proposed module interfaces and shows standing connections and sequence diagrams for 15 scenarios. The [scenario index](../docs/firmware-research/07-module-interface-decisions.md) links to each view.

The [firmware architecture recommendation](../docs/firmware-research/README.md) illustrates typed connectors, patch format and processing placement. See the [TDM transport proposal](../docs/firmware-research/08-tdm-peer-transport.md) and [button polling model](../docs/firmware-atlas.html#polling).

Firmware for the RP2040 and RP2350 targets is planned for the Raspberry Pi Pico SDK with CMake. The SDK version, board definitions, and build targets are pending.

The [illustrated breadboard build guide](breadboard-builds.md) covers USB-only bring-up and off-the-shelf add-ons for development without custom PCBs.

- Use the [Four-slot Base GPIO map](../hardware/base/interface/base_gpio_map.csv) or the [Two-slot Base GPIO map](../hardware/base-two-slot/interface/base_gpio_map.csv) for the chosen flat base. See the [stack connector pinout](../hardware/base/interface/connector_pinout.csv) and [debug pinout](../hardware/base/interface/debug_pinout.csv).
- Use the [Compact Base GPIO map](../hardware/base-dual-face/interface/gpio_map.csv) for the dual-face controller and distinguish the two stack faces by discovery bus.
- See the [Processing root schematic](../hardware/processing/miniMIDI_Processing_A3.kicad_sch) and [stack, discovery and service sheet](../hardware/processing/03_Stack_discovery_and_service.kicad_sch) for RP2350A, TDM and IRQ wiring. The [Wireless Processing notes](../hardware/processing-esp32/START_HERE.md) cover the ESP32-S3 board.
- Use the [Audio connector pinout](../hardware/audio/connector_pinout.csv), [UI button map](../hardware/ui/button_map.csv), [OLED pinout](../hardware/ui/oled_pinout.csv), and [LED pixel map](../hardware/led/Interface/pixel_map.csv) when implementing the module interfaces.
- Spacer advances the logical stack height without an I²C discovery device. The Base firmware needs to continue scanning past the empty address. See the [spacer wiring](../hardware/base/interface/connector_pinout.csv).

The original miniMIDI contains the earlier Pico SDK build and synthesis and configuration experiments. [Original miniMIDI source](https://github.com/NevynIt/miniMIDI)

GridPico provides a working reference for native USB with CDC diagnostics, a separate PIO USB host path, and BOOTSEL recovery on an RP2040-Zero. [Pico target documentation](https://github.com/NevynIt/gridpico/blob/main/api/pico-target.md)

The [visual guide](../docs/product-guide/miniMIDI-v2.md) illustrates discovery and addressing for the current boards.
