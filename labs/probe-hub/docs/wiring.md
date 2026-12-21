# Three-YD wiring archive

The [current four-board connections](../../environment/BENCH.md) are in the shared bench guide.

Use the [Zero bench build](../artifacts/zero/probe-hub-zero-bench.uf2) and its [checksum](../artifacts/zero/probe-hub-zero-bench.uf2.sha256) for the installed harness. **Keep the old hub and sides images idle on these wires. All three slots have changed.** See [changeover and role checks](operations.md#long-edge-wiring-and-yd-roles).

Five connections per target carry ground, SWD and UART. The Zero connects to the PC by USB. The probe handles programming and UART tests over its own leads. Leave RUN and BOOT open. A takes power from its PC USB cable. The [compiled pin check](../tests/check_usb.py) compares the profiles with the tables below. Use `host/probe info` and `host/probe pins N` to check the running probe. Stock-board demos have no electrical debug functions.

## miniMIDI bench

The [signal diagram](bench.svg) labels the YDs by role. The [full build guide](bench-build.md), [pin chart](bench-pinout.svg) and [wire checklist](bench-wires.csv) use slots 1, 2 and 3 for A, B and C respectively. Confirm actual slot identities during commissioning. The board positions below use the view with the white probe cable at the upper left and A at the lower left.

| YD role | USB connections | Local peripherals |
|---|---|---|
| A · Main, lower left | Native USB device to PC over the grey braided cable. PIO USB host through the green USB-C breakout to the black hub. | Microphone 1, amplifier and speaker 1, SPI microSD reader |
| B · Upper right | Native USB device on the black hub, hosted by A | Microphone 2, OLED, addressable RGB strip |
| C · Lower right | Native USB host for the self-powered hub, headset sound card, second miniMIDI RP2040-Zero and APC Key 25 | Amplifier and speaker 2 |

A controls B and C over I²C and supplies TDM bit clock and frame sync. [Rows 35–40](bench-build.md#a-three-way-connection-per-breadboard-row) join the three YDs. A drives D0, B drives D1 and C drives D2. Leave GP7 open on all three YDs. Keep the Zero’s GP7 connected to C’s SWDIO. Each microphone and speaker amplifier uses a local I²S connection to its assigned YD. The Zero on the white cable is the probe for all three YDs.

## Direct wires

Power down before wiring. Label the boards by probe slot 1, 2 and 3. Use one column per board. All GP numbers in the three numbered columns are **GPIO labels on the Zero**. Only ground is shared between probe connections. Keep the four signal wires for each slot together, short and separate from the other slots.

### Long edges only

Hold the [Zero](https://www.waveshare.com/w/upload/1/1f/900px-RP2040-Zero-details-7.jpg) component side up, USB at the top. On the right, GP0–3 serve B and GP4–7 serve C. On the left, GP29 down to GP26 serve A. Leave GP8, GP14, GP15, both supply pins, the short edge and the underside unused. Keep the barrel jack clear of the signal rows.

| Same connection on each YD-RP2040 | Zero for board 1 · A | Zero for board 2 · B | Zero for board 3 · C |
|---|---|---|---|
| Debug header GND | Center GND · white | Center GND · black | Center GND · grey |
| Debug header SWDIO | GP27 yellow | GP2 blue | GP7 yellow |
| Debug header SWCLK | GP26 orange | GP3 purple | GP6 orange |
| GP1 RX, physical pin 2 | GP28 TX green | GP0 TX green | GP4 TX green |
| GP0 TX, physical pin 1 | GP29 RX blue | GP1 RX blue | GP5 RX blue |
| RUN, physical pin 30 | Leave open | Leave open | Leave open |
| Serial peripheral on Zero | PIO1 | UART0 | UART1 |

The three green **probe** wires go to the corresponding YD RX. Of B’s two blue probe wires, Zero GP1 receives UART and Zero GP2 carries SWDIO. Each YD also has a [separate I²C pair](bench-build.md#a-three-way-connection-per-breadboard-row) on blue GP2 and green GP3. The bench firmware sets both SWD directions using an explicit mask. Starting at GP3 and taking the next pin would include C’s TX on GP4.

The two low-facing YD headers read **GND, CK, IO, 3V3** from left to right. The upper-right B header reads **3V3, IO, CK, GND**. A and C’s ground colors and CK/IO order follow the visible plug order. Verify against the header labels before first use. Check continuity along the center GND rail with power removed. Keep all debug 3V3 pins open.

### Earlier sides profile

This is the [previous long-edge layout](../artifacts/zero/probe-hub-zero-sides.uf2). It uses the same GPIO set with different functions. Keep it for the old harness only.

| Same connection on each YD-RP2040 | Zero for board 1 | Zero for board 2 | Zero for board 3 |
|---|---|---|---|
| Debug header GND | GND | GND | GND |
| Debug header SWDIO | GP3 | GP7 | GP27 |
| Debug header SWCLK | GP2 | GP6 | GP26 |
| GP1 RX, physical pin 2 | GP4 TX | GP0 TX | GP28 TX |
| GP0 TX, physical pin 1 | GP5 RX | GP1 RX | GP29 RX |
| RUN, physical pin 30 | Leave open | Leave open | Leave open |
| Serial peripheral on Zero | UART1 | UART0 | PIO1 |

The YD inputs GP26 and GP27 select each role locally. In the earlier sides profile, Zero GP26 and GP27 went to C’s debug header. The installed bench profile routes them to A. See the [common GPIO assignments and jumpers](bench-build.md).

### Original hub profile

This is the [commissioned readback](results/final.txt) for `1.0-hub-1a19c9020ddc`. Keep this table for the original harness. Slot 1 matches the earlier sides arrangement. The installed bench arrangement changes all three slots.

| Same connection on each YD-RP2040 | Zero for board 1 | Zero for board 2 | Zero for board 3 |
|---|---|---|---|
| Debug header GND | GND | GND | GND |
| Debug header SWDIO | GP3 | GP7 | GP11 |
| Debug header SWCLK | GP2 | GP6 | GP10 |
| GP1 RX, physical pin 2 | GP4 TX | GP12 TX | GP8 TX |
| GP0 TX, physical pin 1 | GP5 RX | GP13 RX | GP9 RX |
| RUN, physical pin 30 | Leave open | Leave open | Leave open |
| Serial peripheral on Zero | UART1 | UART0 | PIO1 |

### Finding the pins

On the full-size [VCC-GND Studio YD-RP2040 pinout](https://github.com/initdc/YD-RP2040/blob/master/YD-2040-PIN.png), look at the component side with the USB-C socket at the top. Check each label on your board before using this orientation. The four bottom pads differ from the three-pin Raspberry Pi Pico debug header.

```text
               YD-RP2040, front
                USB-C at top
 GP0 TX  (1) ● ┌───────────────┐ ● (40) Vout (VBUS)  open
 GP1 RX  (2) ● │               │ ● (39) Vin (VSYS)   B/C only, A open
 GND     (3) ● │               │ ● (38) GND    supply return
               │               │
               │               │ ● (30) RUN    leave open
               │               │
               └──■───●───●───●┘
                 3V3  IO  CK  GND
                 open │   └─────── Zero SWCLK
                      └─────────── Zero SWDIO
```

Cross the UART pair. The Zero's TX goes to YD GP1 (RX), and YD GP0 (TX) goes to the Zero's RX. The [target fixture](../src/target.cpp) uses UART0 at **115200 baud, 8N1**, without hardware flow control. Each board will be identified and flashed over its own SWD pair before the [UART tests](verification.md#repeatable-physical-tests).

### Power and commissioning

The photographed **YD-RP2040 2022-V1.3** labels [Vout (VBUS) on p40 and Vin (VSYS) on p39](https://www.nznelectronics.co.nz/apps/nzn/doc/rp2040-development-board-usb-c-16mb-flash-pico-compatible/46734904918112#page=1). The builder confirmed a diode between C’s p40 and USB VBUS. [Check the host supply](yd-rp2040-usb-power.md) before connecting the powered hub’s upstream data cable. The lower green breakout with the black cable is A’s PIO host port. Only the upper breakout with the white cable is a power inlet.

1. With power off, join the upper inlet’s USB ground, probe GND and p38 on A, B and C first. Keep a return alongside each SWD pair and join p13 on the three YDs at row 36 beside the TDM clock. See [all ground connections on sheet 11](bench-power.pdf). Use 3.3 V logic. Leave the Zero's 5 V and 3V3 pins disconnected from the targets. Leave the YD debug 3V3 pad open.
2. Use PC USB for the probe (white) and A (grey braided). Leave A Vin p39 open. Use the [powered hub’s two leads](bench-build.md#supply-and-usb-connections). The 12 V brick goes only to the hub (119). One verified 5 V power-only port feeds the white inlet (120). Disconnect the previous supply. Leave only that inlet’s D− and D+ open. B and C use Vin p39 with a GND p38 return each. The strip and [black hub on the lower breakout](bench-build.md#a-hosts-b-through-the-black-hub) share this 5 V output. Lower V is red +5 V, D− is orange to A GP17, D+ is yellow to A GP16 and G is black to both A p23 and center GND. Keep that externally fed port off the PC. Leave both hub data paths disconnected for the initial SWD and UART tests. Leave all Vout p40 pins open. Never bridge p39 to p40, parallel power sources or apply 5 V to a GPIO, SWD or 3V3 pad.
3. Keep all four boards powered throughout use. Avoid driving an unpowered board. Before removing power, end SWD sessions, deselect and turn UARTs off. Disconnect signal leads before operating just one side.
4. Start with `host/probe diagnostics` and `host/probe selftest`. At rest, expect `oe=00000000 pulls=00000000`. Confirm each UART pair before `host/probe uart 1 on` and repeat for each wired slot. Opening a terminal alone cannot enable a released pair.
5. If the original target stays, keep it in slot 1. If a YD replaces it, remove the original board from that slot first. The host checks [fixed slot identities](operations.md#fixed-slot-programming) before programming. A planned replacement requires commissioning its new ID. Never connect two boards to the same signal pair.

## Why leave RUN out?

Only the original harness supports the optional RUN wiring. The `run` build reserves Zero GP1, GP26 and GP27 respectively for the Pico RUN input. It drives low for 500 µs or releases. It cannot remove the Zero's reset-time pulls before application startup. The Pico's weak RUN pull-up and a Zero pull-down may give an indeterminate voltage. No direct RUN wires are recommended on this bench. Use the default SWD watchdog reset. If SWD cannot reach a target the command fails.

GP15 stays free for the SDK USB workaround. GP16 is the Zero's built-in RGB LED, used only in the `led` profile. The `pio1` comparison profile keeps the table intact and routes the existing Target 1 UART pair through PIO instead of UART1.

## Limits of direct wiring

An enabled UART TX idles high, even while the selected debug slot changes. A Pico TX can also source current into a powerless probe. Ordinary SWD output and the temporary pull-up on selected SWDIO have the same concern. A powered target could lose power without any prior USB indication. Defaulting to released inputs and disabling pulls in application code helps during normal operation. It cannot guarantee zero leakage, glitch-free reset or isolation across asymmetric power loss, including the ROM interval. If independent power cycling becomes necessary, disconnect signal wires first or provide hardware isolation with powered-off protection. Do not use a connected unpowered Pico as a test load.

See the [electrical review and primary sources](design-review.md#direct-wiring-risks), the [Zero schematic](https://files.waveshare.com/upload/4/4c/RP2040_Zero.pdf), [Pico pinout](https://datasheets.raspberrypi.com/pico/pico-datasheet.pdf#page=8) and [RP2040 GPIO functions](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf#page=14).
