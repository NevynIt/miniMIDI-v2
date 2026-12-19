# Board C and the self-powered USB hub

**The builder confirmed a diode between C’s USB-C VBUS and VOUT p40.** Keep regulated 5 V on VIN p39, common ground on p38 and VOUT p40 open. Do not jumper p39 to p40. The YD can run and show voltage on p40 while the USB-C socket has no power.

The new hub takes its own **12 V, 2.5 A brick** at its DC input only. One dedicated 5 V USB charging port replaces the old supply through the upper white inlet. [Check cold startup and port limits](bench-build.md#supply-and-usb-connections). Keep the old supply disconnected. The 30 W rating cannot establish the single-port current limit.

**Measured on this rig.** The builder previously ran this same self-powered hub on GridPico without upstream VBUS and confirmed that power does not flow to it from C’s VIN. With the wiring unchanged, C [enumerated both hub controllers and all three devices](quiet-bench-results.md#usb-surfaces-and-host-drivers), drove APC pad LEDs and completed duplex transfers with the empty USB audio adapter. No extra supply or jumper was needed for these tests.

[USB 2.0 §7.2.1](https://www.alsa-project.org/files/pub/datasheets/usb/usb_20.pdf#page=199) specifies VBUS-dependent attachment. Treat this behavior as specific to the installed hub. Enumeration cannot establish supply current limits, reverse isolation or standards compliance. The [protected host supply](#provide-upstream-vbus-while-keeping-native-usb) below is an alternative for a different hub that requires upstream VBUS.

[Meter check for a replacement board](yd-usb-check.pdf) · [Proposed host wiring](#provide-upstream-vbus-while-keeping-native-usb)

This is the lower-right YD-RP2040, with USB facing down. On its left edge, count **up** from the bottom corner to find p40, p39 and p38. The [wiring checklist](bench-wires.csv) covers C’s supply at 006–007 and the powered hub at 061–062 and 119–120. [A’s black hub](bench-build.md#a-hosts-b-through-the-black-hub) already has its own feed at the lower green breakout. Leave A and B unchanged.

## What the evidence says

The builder’s rear photo reads **YD-RP2040 2022-V1.3**. The [V1.3 reseller sheet](https://www.nznelectronics.co.nz/apps/nzn/doc/rp2040-development-board-usb-c-16mb-flash-pico-compatible/46734904918112#page=1) also calls p40 Vout/VBUS and p39 Vin. Neither gives a circuit or a reverse-feed rating. I could verify the [VCC-GND schematic for 2022-V1.1](https://iot-kmutnb.github.io/blogs/rpi-rp2040/images/yd_2040_v1.1_schematic.pdf#page=1) but could not verify a manufacturer schematic for V1.3.

The older drawing shows two diodes inside D2. The [BAT54C pin diagram](https://assets.nexperia.com/documents/data-sheet/BAT54C.pdf#page=1) shows their common cathode. Arrows below show the normal direction of current on **V1.1**.

```text
VIN p39  ──────►|────┐
                     ├── V+ (p40) ── F1 ── 3.3 V regulator ── RP2040
USB-C VBUS ────►|────┘
```

In this circuit either input powers the YD. Joining p39 to p40 bypasses **only the VIN diode**. The USB diode still blocks power going out to the hub. If a board instead connects p40 directly to USB VBUS, the same jumper could make the socket live and feed the external rail from a PC connected later. Neither case gives a safe host-enable jumper.

- A [V1.3 owner’s measurements](https://forums.raspberrypi.com/viewtopic.php?start=25&t=375352) (gmx, 3 November 2024) report a diode drop of 0.61–0.67 V at 180–210 mA and a separate fuse drop. This supports the presence of the input circuitry. It does not settle p40 continuity on C.
- [Another YD owner](https://forums.raspberrypi.com/viewtopic.php?start=25&t=335481) (arkadi, 30 December 2022) tried power at VIN and at VOUT separately. Neither powered a USB device. The revision is unspecified. The [PS2x2Pico modification](https://github.com/No0ne/ps2x2pico#troubleshooting) joins pads at the diode package. It changes power isolation. Do not copy it on this bench.
- Raspberry Pi’s [J6 host jumper](https://datasheets.raspberrypi.com/rp2040/hardware_design_with_rp2040.pdf#page=19) connects a carrier’s incoming 5 V to an official Pico’s actual micro-USB VBUS, ahead of the VSYS diode. That example depends on the Pico’s wiring.

## Check C without soldering

1. Disconnect hub power, both PC cables, hubs and any other feeds. Isolate C from powered signal lines including the probe. Let capacitors discharge and confirm zero voltage first. Use the meter’s **COM and V/Ω** jacks. Disconnect C’s red VIN lead from the shared rail to rule out parallel loads. [Fluke’s diode test procedure](https://www.fluke.com/en-us/learn/blog/digital-multimeters/how-to-test-diodes) covers polarity and power removal.
2. Plug a known-good, plain USB-A to USB-C cable into C. **Leave the USB-A plug loose and unpowered throughout.** On its row of four flat contacts, one outer contact is GND (pin 4). Identify it by continuity to p38. The opposite outer contact is socket VBUS (pin 1). Ignore the middle contacts and metal shell. A passive plug breakout labelled GND and VBUS works too. See [USB-IF Type-C, table 3-13](https://www.usb.org/sites/default/files/USB%20Type-C%20Spec%20R2.0%20-%20August%202019.pdf#page=78).
3. If both contacts read like ground or neither does, stop and check the cable and wiring. Otherwise compare resistance from **the loose plug’s VBUS to p40** with the shorted probe reading. Swap probes and let each reading settle. If unclear, use diode mode in both directions. Remove the test cable and reconnect VIN before restoring power.

| What the meter shows | What it means |
|---|---|
| Near lead and cable resistance both ways | A direct path looks likely. Leave p40 open. A jumper here could put permanent 5 V on the socket. |
| Forward drop with red on USB VBUS and black on p40, high or OL in reverse | Consistent with a diode from USB into the board. The proposed jumper cannot drive the hub through it. The same pattern with red on p39 and black on p40 further supports the drawing. |
| Open both ways, opposite polarity or unstable | The path is unresolved. Recheck the cable or use a labelled plug breakout. Other components can affect in-circuit readings. |

This identifies a possible current path. To verify actual source operation, use a **USB-C sink test fixture** presenting Rd, powered only from the port under test. Power the isolated YD at VIN, with the loose cable removed. Measure at the fixture in **DC volts**. Check both orientations and the voltage under a known safe load. A proper source leaves an empty socket off, then supplies nominal 5 V on attachment. A lit LED alone cannot establish this. [TI explains the attach sequence and backfeed risk](https://www.ti.com/document-viewer/lit/html/SSZT748/GUID-8EF72458-ECA3-4FF5-86B1-AFA60AEFF352).

## Provide upstream VBUS while keeping native USB

The [RP2040 USB controller, §4.1.2.10](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf#page=384) can control an external switch. It cannot generate 5 V. The [bench role table](../src/yd_bench.hpp) assigns the native host to C. The [UART test image](../src/target.cpp) does not enumerate USB devices.

To provide upstream VBUS, use a **dedicated USB 2.0 host adapter with an external 5 V input and the board-side VBUS disconnected**. Retain the native data pair at C’s USB-C plug. The following is a proposed bench fixture, untested on C.

```text
Port +5 V    ───┬────► C VIN p39
                └────► protected host power switch ──► hub upstream VBUS
C USB-C plug D+ ◄────────────────────────────────────► hub upstream D+
C USB-C plug D− ◄────────────────────────────────────► hub upstream D−
USB GND     ────────── C GND p38 and USB GND ───────── hub upstream GND
C USB-C plug VBUS and p40 each stay open
```

- If the powered hub’s upstream lead ends in a USB-A plug, a **USB-A female** host output avoids adding a second Type-C socket. Use a short data pair and a current-limited, backfeed-protected 5 V branch. On that output, pins 1, 2, 3 and 4 carry VBUS, D−, D+ and GND respectively. Verify that the adapter passes data with **zero** input VBUS. [An example injector design](https://smallrun.net/shop/pcbstudios/usb-2-0-power-injector) illustrates supply separation. Confirm connectors and protection on the chosen hardware. Keep this dedicated fixture off PC ports.
- For a **USB-C female** host output, use a source controller on that output’s own CC1/CC2 pins and a protected switch. Keep C’s CC pins separate. V1.1 has 5.1 kΩ pull-downs on both CC pins, typical of a sink. A source presents pull-ups and switches VBUS on after detecting a sink. See [USB Type-C R2.5, fig. 4-7](https://www.usb.org/document-library/usb-type-cr-cable-and-connector-specification-release-25), [TI’s host circuit, fig. 8-9](https://www.ti.com/lit/ds/symlink/tusb320.pdf#page=23) and [switch protection, §8.3](https://www.ti.com/lit/ds/symlink/tps2553.pdf#page=15).

Keep the **upstream data cable** separate from the charging lead. Never feed power into a peripheral port or use a Y cable tying supplies together. Start with the hub’s data ports empty. Check the charging output under load and through a reset of C. Then follow the [audio, Zero and APC Key 25 checks](bench-build.md#c-hosts-the-powered-hub).
