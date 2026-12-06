# Standalone MCU modules and USB service

Design each miniMIDI module with its own MCU to boot, accept firmware, and perform its local function with the Base removed. Provide a native USB device path where the MCU supports it. A module can expose USB through an onboard receptacle or an off-board breakout. The TRS MIDI and Eurorack concepts use the same breakout and can run from a USB host or a qualified 5 V USB supply. The Base can still provide routing, clocking and configuration when stacked.

## Shared six-pin service header

Both 69.8 × 50 mm A0 boards reserve a **1×6, 2.00 mm pitch, top-entry header at the short edge**. In the top view, pin 1 is at `(1.9, 20.0) mm` relative to the upper-left PCB corner. The pins run along the edge toward increasing Y. The 2.6 × 13 mm plan-view envelope runs from X = 0.6 to 3.2 mm and Y = 18.5 to 31.5 mm. The closest courtyard projections in the A0 CAD files are 0.115 mm apart. A 12 × 2 mm straight header is a mechanical reference. Select the mating connector and pin-1 marking together and check the plug, cable exit, mating height, tails and strain relief in both stack orientations. An adjacent bay can block side access, so use a top-entry harness and route it to a reachable panel position. [Existing stack geometry](processing-esp32/miniMIDI_Processing_ESP32_A1.kicad_pcb) · [2 mm header example](https://www.harwin.com/products/M22-2510605)

| Pin | Signal | Breakout connection |
| --- | --- | --- |
| 1 | `USB_VBUS` | 5 V from the USB receptacle |
| 2 | `GND` | Signal and power return |
| 3 | `USB_DM` | D− |
| 4 | `USB_DP` | D+ |
| 5 | `GND` | Second ground beside the data pair |
| 6 | `BOOT_REQ_N` | Optional momentary button to GND |

Use a USB-C device breakout with the two USB 2.0 data pairs joined by polarity at the receptacle, separate sink pull-downs on CC1 and CC2, and USB data-line ESD protection near the receptacle. Keep the internal harness short and carry D+/D− as a pair. The RP2350A uses 27 Ω series resistors near the PHY. Sense USB VBUS ahead of the power selector so the local USB device can detect host power while the module runs from the stack. [Raspberry Pi hardware design guide](https://datasheets.raspberrypi.com/rp2350/hardware-design-with-rp2350.pdf) · [USB Type-C cable and connector specification](https://www.usb.org/document-library/usb-type-cr-cable-and-connector-specification-release-25)

## Recovery and standalone power

- **Flashing.** Provide on-board BOOTSEL and RUN access plus SWD pads. The optional breakout button asserts the local BOOTSEL circuit through `BOOT_REQ_N`, keeping the flash chip-select trace local. Hold BOOTSEL while powering the board or pulsing RUN, then load the UF2 over native USB. Keep this recovery path usable with blank flash and with the Base removed. [Raspberry Pi BOOTSEL documentation](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html#drag-and-drop)
- **Power.** Feed the local regulators through a protected, reverse-current-blocking source selector. Prefer stack 5 V when present and use USB VBUS when detached. Keep USB data available in either case. Preserve the stack 5 V pass-through and prevent either supply from energizing the other, including when a module is plugged into an unpowered Base.
- **Startup and routing.** Bring up the MCU from either source. Keep add-on loads and external outputs inactive until their supplies are valid. Budget for USB current and inrush in BOOTSEL, at attach, after enumeration and in suspend. For standalone power from a wall supply, qualify the supply and full module load together. Start the standalone firmware profile without waiting on the Base. Keep stack-side outputs inactive until the Base explicitly grants the relevant bus resources.

The first hardware check should cover UF2 flashing with the Base removed, standalone operation from USB power, USB data with the stack supplying power, and reverse-current isolation with either source off. Check both USB-C plug orientations and actual harness fit before freezing the breakout footprint.
