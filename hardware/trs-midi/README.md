# TRS MIDI module A0

The A0 project contains the schematic and PCB layout. The saved PCB passes KiCad connectivity, design rule and schematic parity checks. [KiCad project](miniMIDI_TRS_MIDI_A0.kicad_pro) · [Verification reports](verification/)

![Top-down TRS MIDI placement and signal path](concept.svg)

The single-bay layout puts **four 3.5 mm TRS MIDI jacks on each long edge**, for four independent inputs and four independent outputs. Local routing can map any input to any output, including a software THRU route.

## Placement and rotation

The 69.8 × 50 mm board uses the common four M2 holes and male-under/female-over stack pattern. Jack opening centers are at **15.4, 28.4, 41.4 and 54.4 mm** from the left board edge on both sides, at 13 mm pitch. The positions mirror about the board center at 34.9 mm. A half-turn swaps the edges and reverses the order on each edge. Every input lands at an input position and every output lands at an output position. Individual port numbers rotate with the board.

| Top view, left to right | 15.4 mm | 28.4 mm | 41.4 mm | 54.4 mm |
| --- | --- | --- | --- | --- |
| Upper edge at 0° | IN 1 | IN 2 | OUT 1 | OUT 2 |
| Upper edge at 180° | IN 3 | IN 4 | OUT 3 | OUT 4 |
| Lower edge at 0° | OUT 4 | OUT 3 | IN 4 | IN 3 |
| Lower edge at 180° | OUT 2 | OUT 1 | IN 2 | IN 1 |

The layout uses the Audio board’s right-angle PJ-3200 jack footprint with a 9 × 14.5 mm placement envelope per jack. The assembled fit check covers all eight jacks, straight and right-angle plugs, adjacent boards and any panel cutouts in both orientations. [Audio jack footprint](../audio/Universal.pretty/XKB_PJ-3200_TRS_THT.kicad_mod) · [Existing stack geometry](../processing-esp32/miniMIDI_Processing_ESP32_A1.kicad_pcb)

## Standalone USB

The six-pin header sits on a short edge, with the USB-C receptacle on a cable-connected breakout. It carries native USB data, 5 V power, ground and an optional BOOTSEL button signal. The RP2350A can take a UF2 directly from a computer with the Base removed. USB power also runs the board by itself. The standalone firmware can load a local TRS-to-TRS route and expose the four inputs and four outputs to a computer as USB MIDI ports. With a USB power supply and no computer, the stored local route can run on its own. [Shared header pinout, power and recovery design](../standalone-usb.md)

## MIDI wiring

Use the **3.5 mm TRS MIDI Type A** pinout on all eight jacks. Use a straight-through, shielded twisted-pair TRS MIDI cable with Type A gear or a passive Type A TRS-to-5-pin-DIN adapter with DIN gear. In the adapter, tip maps to DIN pin 5, ring to pin 4, and sleeve to pin 2. A Type B device needs a cable that swaps tip and ring between Type A and Type B. [MIDI Association TRS specification](https://midi.org/specification-for-use-of-trs-connectors-with-midi-devices) · [Type A and B adapter pinouts](https://midi.org/updated-how-to-make-your-own-3-5mm-mini-stereo-trs-to-midi-5-pin-din-cables)

## Circuit blocks

| Block | Placement and role |
| --- | --- |
| TRS MIDI input | One optocoupler and protection network per jack. Keep each cable-side current loop isolated from stack ground, with the input sleeve treatment taken from the TRS MIDI specification. Place two receivers behind each input bank. |
| TRS MIDI output | One 3.3 V MIDI current-loop driver per jack, with two drivers behind each output bank. Keep the loop idle through reset and check the effect of tip, ring and sleeve momentarily bridging during plug insertion. |
| MCU | RP2350A, 2 MiB external QSPI NOR, crystal, decoupling, RUN/boot and SWD pads. Use the two hardware UARTs for pairs 1 and 2, and budget two RX and two TX PIO state machines for pairs 3 and 4. Each input and output has its own stream and queue. Use internal SRAM with no PSRAM or microSD. |
| Power and USB | Stack 5 V or USB VBUS feeds a reverse-current-blocking selector and the local 3.3 V supply. Native USB goes directly to the module MCU through the service header. |
| Stack | Carry the stack signals through and copy the height-shift wiring. Use the height-strapped TCA9546A and descriptor EEPROM at `0x50` for discovery, with the MCU as an I²C target for commissioning. Route BCLK, FS and the shared MCU TDM data lanes to the MCU for runtime messages. |

See the [MIDI Association electrical specification](https://midi.org/5-pin-din-electrical-specs), [Raspberry Pi hardware design guide](https://datasheets.raspberrypi.com/rp2350/hardware-design-with-rp2350.pdf), [Raspberry Pi UART and PIO documentation](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html), and [stack discovery schematic](../processing-esp32/03_Stack_and_discovery.kicad_sch).

## Base communication

Keep per-port parsing and transmit queues on the MIDI I/O board. The first stacked routing profile uses the Base Router. The board publishes normalized input events in its assigned TDM slots and accepts addressed output events. At 31.25 kbit/s with 8N1 framing, four inputs can carry 12,500 serial bytes/s. Start the four-input load test with three 16-bit auxiliary words per TDM frame and verify the actual packet mix, transmit queues and coexistence with audio. [TDM capacity and setup](../../docs/firmware-research/08-tdm-peer-transport.md) · [DIN piano sequence](../../docs/firmware-atlas.html#piano-sustain/sequence)

MIDI output 2 uses UART1 TX on GPIO24. The prototype checks cover plug clearance, the Type A electrical circuits and UART and PIO traffic.
