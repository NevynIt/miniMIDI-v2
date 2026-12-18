# Can board C power the red hub?

**The builder confirmed a diode between C’s USB-C VBUS and VOUT p40.** Keep the adapter’s regulated 5 V on VIN p39, common ground on p38 and VOUT p40 open. Do not jumper p39 to p40. The YD can run and show voltage on p40 while the USB-C socket has no power.

A self-powered hub is under consideration. Its own supply could carry the headset adapter, miniMIDI Zero and APC Key 25. On this [USB 2.0 link (§7.2.1)](https://www.alsa-project.org/files/pub/datasheets/usb/usb_20.pdf#page=199), even a self-powered hub needs upstream VBUS to signal attachment. Plan for a [protected host supply](#power-the-red-hub-while-keeping-native-usb) and check that the hub cannot feed power back to C. The hub model and enumeration remain unverified.

[Meter check for a replacement board](yd-usb-check.pdf) · [Proposed host wiring](#power-the-red-hub-while-keeping-native-usb)

This is the lower-right YD-RP2040, with USB facing down. On its left edge, count **up** from the bottom corner to find p40, p39 and p38. The [wiring checklist](bench-wires.csv) covers C’s supply at 006–007 and the red hub at 061–062. [A’s black hub](bench-build.md#a-hosts-b-through-the-black-hub) already has its own feed at the lower green breakout. Leave A and B unchanged.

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

1. Disconnect the adapter, both PC cables, hubs and any other feeds. Isolate C from powered signal lines including the probe. Let capacitors discharge and confirm zero voltage first. Use the meter’s **COM and V/Ω** jacks. Disconnect C’s red VIN lead from the shared rail to rule out parallel loads. [Fluke’s diode test procedure](https://www.fluke.com/en-us/learn/blog/digital-multimeters/how-to-test-diodes) covers polarity and power removal.
2. Plug a known-good, plain USB-A to USB-C cable into C. **Leave the USB-A plug loose and unpowered throughout.** On its row of four flat contacts, one outer contact is GND (pin 4). Identify it by continuity to p38. The opposite outer contact is socket VBUS (pin 1). Ignore the middle contacts and metal shell. A passive plug breakout labelled GND and VBUS works too. See [USB-IF Type-C, table 3-13](https://www.usb.org/sites/default/files/USB%20Type-C%20Spec%20R2.0%20-%20August%202019.pdf#page=78).
3. If both contacts read like ground or neither does, stop and check the cable and wiring. Otherwise compare resistance from **the loose plug’s VBUS to p40** with the shorted probe reading. Swap probes and let each reading settle. If unclear, use diode mode in both directions. Remove the test cable and reconnect VIN before restoring power.

| What the meter shows | What it means |
|---|---|
| Near lead and cable resistance both ways | A direct path looks likely. Leave p40 open. A jumper here could put permanent 5 V on the socket. |
| Forward drop with red on USB VBUS and black on p40, high or OL in reverse | Consistent with a diode from USB into the board. The proposed jumper cannot drive the hub through it. The same pattern with red on p39 and black on p40 further supports the drawing. |
| Open both ways, opposite polarity or unstable | The path is unresolved. Recheck the cable or use a labelled plug breakout. Other components can affect in-circuit readings. |

This identifies a possible current path. To verify actual source operation, use a **USB-C sink test fixture** presenting Rd, powered only from the port under test. Power the isolated YD at VIN, with the loose cable removed. Measure at the fixture in **DC volts**. Check both orientations and the voltage under a known safe load. A proper source leaves an empty socket off, then supplies nominal 5 V on attachment. A lit LED alone cannot establish this. [TI explains the attach sequence and backfeed risk](https://www.ti.com/document-viewer/lit/html/SSZT748/GUID-8EF72458-ECA3-4FF5-86B1-AFA60AEFF352).

## Power the red hub while keeping native USB

The [RP2040 USB controller, §4.1.2.10](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf#page=384) can control an external switch. It cannot generate 5 V. The [bench role table](../src/yd_bench.hpp) assigns the native host to C. The [UART test image](../src/target.cpp) does not enumerate USB devices.

To provide upstream VBUS, use a **dedicated USB 2.0 host adapter with an external 5 V input and the board-side VBUS disconnected**. Retain the native data pair at C’s USB-C plug. The following is a proposed bench fixture, untested on C.

```text
Adapter +5 V ───┬────► C VIN p39
                └────► protected host power switch ──► hub upstream VBUS
C USB-C plug D+ ◄────────────────────────────────────► hub upstream D+
C USB-C plug D− ◄────────────────────────────────────► hub upstream D−
Adapter GND ────────── C GND p38 and USB GND ───────── hub upstream GND
C USB-C plug VBUS and p40 each stay open
```

- If the red hub’s tethered adapter is its USB-A upstream option, a **USB-A female** host output avoids adding a second Type-C socket. Use a short data pair and a current-limited, backfeed-protected 5 V branch. On that output, pins 1, 2, 3 and 4 carry VBUS, D−, D+ and GND respectively. Verify that the adapter passes data with **zero** input VBUS. [An example injector design](https://smallrun.net/shop/pcbstudios/usb-2-0-power-injector) illustrates supply separation. Confirm connectors and protection on the chosen hardware. Keep this dedicated fixture off PC ports.
- For a **USB-C female** host output, use a source controller on that output’s own CC1/CC2 pins and a protected switch. Keep C’s CC pins separate. V1.1 has 5.1 kΩ pull-downs on both CC pins, typical of a sink. A source presents pull-ups and switches VBUS on after detecting a sink. See [USB Type-C R2.5, fig. 4-7](https://www.usb.org/document-library/usb-type-cr-cable-and-connector-specification-release-25), [TI’s host circuit, fig. 8-9](https://www.ti.com/lit/ds/symlink/tusb320.pdf#page=23) and [switch protection, §8.3](https://www.ti.com/lit/ds/symlink/tps2553.pdf#page=15).

Use the red hub’s **upstream cable only**. Never feed one of its peripheral ports or use a Y cable tying two supplies together. Start with the hub empty. On [default USB 2.0 power, §7.2.1](https://www.alsa-project.org/files/pub/datasheets/usb/usb_20.pdf#page=199), budget 100 mA before configuration and at most 500 mA total after configuration, including the hub. Each downstream port on this bus-powered hub gets at most 100 mA. Reserving 500 mA leaves **1.3 A before margin** on the shared 1.8 A adapter for B, C, the black hub, strip and amplifiers. Check actual peaks. Follow the [audio, Zero and APC Key 25 checks](bench-build.md#c-hosts-the-red-hub). A self-powered hub can supply larger loads but still needs VBUS at its upstream connection to signal attachment.
