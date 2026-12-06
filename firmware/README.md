# Firmware

miniMIDI v2 firmware is planned for the Raspberry Pi Pico SDK with CMake. The SDK version, board definitions, and build targets are pending.

- Use the [four-slot Base A1 GPIO map](../hardware/base/interface/base_gpio_map.csv) or the [two-slot GPIO map](../hardware/base-two-slot/interface/base_gpio_map.csv) for the chosen flat base. See the [stack connector pinout](../hardware/base/interface/connector_pinout.csv) and [debug pinout](../hardware/base/interface/debug_pinout.csv).
- Use the [Compact Base A0 GPIO map](../hardware/base-dual-face/interface/gpio_map.csv) for the dual-face controller and distinguish the two stack faces by discovery bus.
- Use the Processing A3 [root schematic](../hardware/processing/miniMIDI_Processing_A3.kicad_sch) and [stack, discovery and service sheet](../hardware/processing/03_Stack_discovery_and_service.kicad_sch) for the RP2350A target, TDM, and IRQ wiring.
- Use the [Audio PJ-3200 connector pinout](../hardware/audio-pj3200/connector_pinout.csv), [UI TWTADE button map](../hardware/ui-twtade/button_map.csv), [OLED pinout](../hardware/ui-twtade/oled_pinout.csv), and [LED pixel map](../hardware/led/Interface/pixel_map.csv) when implementing the module interfaces.
- Spacer A2 advances the logical stack height without an I²C discovery device. The Base firmware needs to continue scanning past the empty address. See the [spacer wiring](../hardware/spacer/connector_pinout.csv).

The original miniMIDI contains the earlier Pico SDK build and synthesis and configuration experiments. [Original miniMIDI source](https://github.com/NevynIt/miniMIDI)

GridPico provides a working reference for native USB with CDC diagnostics, a separate PIO USB host path, and BOOTSEL recovery on an RP2040-Zero. [Pico target documentation](https://github.com/NevynIt/gridpico/blob/main/api/pico-target.md)

The [visual guide](../docs/product-guide/miniMIDI-v2.md) illustrates discovery and addressing for the current boards.
