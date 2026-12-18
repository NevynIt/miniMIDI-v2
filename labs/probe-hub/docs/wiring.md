# Wiring the Waveshare RP2040-Zero to three RP2040 Picos

Use the [Zero hub build](../artifacts/zero/probe-hub-zero-hub.uf2) with SWD reset. Its [pin table](../src/pins.h) is checked against the compiled ELF by [check_usb.py](../tests/check_usb.py). On the running hub, `host/probe pins 1`, `pins 2` and `pins 3` report the actual assignments. Verify the profile with `host/probe version`. The two stock-board demos have no electrical debug functions.

**Current bench** — Only the Target 1 debug header is confirmed. Leave this connection intact. There is no RUN wire. The other slots and all three serial pairs are for later connection. Keep UARTs off until each pair is confirmed. Wait for commissioning of the Zero before adding the other boards.

## Direct wires

All signal numbers below are **Zero GPIO labels**, except in the column naming the Pico end. Read the silk labels on each debug header. Do not infer the order by looking at the underside of a board.

| Pico end | Zero to Target 1 | Zero to Target 2 | Zero to Target 3 |
|---|---|---|---|
| Debug header GND | GND | GND | GND |
| Debug header SWCLK | GP2 | GP6 | GP10 |
| Debug header SWDIO | GP3 | GP7 | GP11 |
| GP1 RX, physical pin 2 | GP4 TX | GP12 TX | GP8 TX |
| GP0 TX, physical pin 1 | GP5 RX | GP13 RX | GP9 RX |
| RUN, physical pin 30 | Leave open | Leave open | Leave open |
| Serial peripheral on Zero | UART1 | UART0 | PIO1 |

```text
PC ── USB data ── Waveshare Zero             Pico in the chosen column
                      GND ─────────────────── GND  (debug header)
                    SWCLK ──────────────────► SWCLK
                    SWDIO ◄─────────────────► SWDIO
                  UART TX ──────────────────► GP1 RX  (pin 2)
                  UART RX ◄────────────────── GP0 TX  (pin 1)
                  no power wire               own supply
```

1. Install wiring with supplies off. Connect common ground first. The three debug grounds can share the Zero ground. A ground alongside the serial pair may also go to Pico pin 3. Keep the leads short and use 3.3 V logic. Never join 3V3, VBUS, VSYS or 5 V between boards.
2. Keep the Zero and every connected Pico separately powered throughout use. Only the Zero needs host data access. Avoid any state with signals driven into an unpowered board. Before removing power, end SWD sessions, deselect and turn UARTs off. Disconnect signal leads before operating just one side.
3. Start with `host/probe diagnostics` and `host/probe selftest`. At rest, expect `oe=00000000 pulls=00000000`. Confirm each UART pair before `host/probe uart 1 on` and repeat for each wired slot. Opening a terminal alone cannot enable a released pair. After a probe restart or USB loss, automation can enable confirmed pairs again.
4. Keep each board on its assigned slot. The [fixture tests](verification.md) identify all populated slots over SWD before erasing. An unexpected or duplicate flash ID stops programming. The first mapping is trusted, so label each set of wires at installation.

## Why leave RUN out?

The optional `run` build reserves Zero GP1, GP26 and GP27 respectively for the Pico RUN input. It drives low for 500 µs or releases. It cannot remove the Zero's reset-time pulls before application startup. The Pico's weak RUN pull-up and a Zero pull-down may give an indeterminate voltage. No direct RUN wires are recommended on this bench. Use the default SWD watchdog reset. If SWD cannot reach a target the command fails.

GP15 stays free for the SDK USB workaround. GP16 is the Zero's built-in RGB LED, used only in the `led` profile. The `pio1` comparison profile keeps the table intact and routes the existing Target 1 UART pair through PIO instead of UART1.

## Limits of direct wiring

An enabled UART TX idles high, even while the selected debug slot changes. A Pico TX can also source current into a powerless probe. Ordinary SWD output and the temporary pull-up on selected SWDIO have the same concern. A powered target could lose power without any prior USB indication. Defaulting to released inputs and disabling pulls in application code helps during normal operation. It cannot guarantee zero leakage, glitch-free reset or isolation across asymmetric power loss, including the ROM interval. If independent power cycling becomes necessary, disconnect signal wires first or provide hardware isolation with powered-off protection. Do not use a connected unpowered Pico as a test load.

See the [electrical review and primary sources](design-review.md#direct-wiring-risks), the [Zero schematic](https://files.waveshare.com/upload/4/4c/RP2040_Zero.pdf), [Pico pinout](https://datasheets.raspberrypi.com/pico/pico-datasheet.pdf#page=8) and [RP2040 GPIO functions](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf#page=14).
