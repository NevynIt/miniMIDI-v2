# miniMIDI development bench wiring

[Interactive map](bench-map.html) · [Installed harness](bench-harness.pdf) · [Breadboard wiring](bench-physical.svg) · [Power sheets](bench-power.pdf) · [Pin chart](bench-pinout.svg) · [Wire checklist](bench-wires.csv) · [Signal diagram](bench.svg) · [Probe pin table](wiring.md)

## Read the boards as they sit

Orient the bench with the probe’s white PC cable at upper left. The [installed harness sheet](bench-harness.pdf) shows the reported wiring and colors, including the PIO USB leads added after the video. The [full drawing](bench-physical.svg) includes the six TDM rows. Their visible colors match the video, but several row contacts are hidden. Dashed USB paths still need power checks before use. Use the Zero **bench** firmware and one shared **yd** test image. The probe still checks the commissioned target IDs. The builder confirmed C’s USB diode. The powered hub, port limits and combined load still need verification.

| Position in top view | Board and slot | Native USB | Local parts |
|---|---|---|---|
| Upper left | Waveshare RP2040-Zero probe | PC, white | SWD and three UARTs |
| Upper right | B · YD-RP2040 · 2 | Device on black hub | Right mic, OLED to the right, pixels |
| Lower left | A · YD-RP2040 · 1 | PC, grey braided USB | Left mic and amp, card, PIO host |
| Lower right | C · YD-RP2040 · 3 | Host for powered hub | Right amp, USB audio, miniMIDI Zero and APC Key 25 |

**GP means GPIO. p means physical header position.** B faces up. Its left edge reads p1 to p20 from top to bottom. A and C face down. Their left edges read p21 to p40 and right edges p20 to p1. Use the [YD pinout](https://github.com/initdc/YD-RP2040/blob/master/YD-2040-PIN.png) and the silk on the actual unit.

### Follow a wire on the breadboards

Open the [interactive map](bench-map.html) in a browser. Scroll over a pin to zoom around it and drag to pan. Change filters or search to compare wires in the same area. **Fit** frames the current selection and resumes automatic framing when you pick a wire. The team copy works offline and contains no bench photographs.

The map and print sheets simplify the cable paths so you can trace each pair. In the **Probe** view, follow green from the Zero to GP1 on each YD and blue from GP0 back to the Zero. The other blue probe lead for B runs from Zero GP2 to SWDIO. The blue I²C lead on each **YD** runs from GP2 to SDA.

Open the [full drawing](bench-physical.svg) and zoom in. Each route has a title with its [checklist number](bench-wires.csv) and endpoints. Rings mark contacts. Crossings stay separate. Slashed circles mark open pins. Use the printed pin or a free hole on its connected strip. Check the right board’s rows 33–40 before using them. On the left, the microSD reader sits between the white power inlet and amp A. On the right, read the OLED header from top to bottom as blue SDA, grey SCL, orange VCC and black GND. Put each pad in a separate row. On the strip, blue is +5 V, white is DIN and black is GND. The [local audio leads](#microphones-and-speakers) and the shared TDM lines use different pins. Rail tap heights are schematic.

The drawing shows the internal pull-up trial. Leave **028 and 032** out and keep b33 and b34 empty. Never replace a resistor with a wire. The USB paths in dashes show a later test. For initial SWD and UART checks, use the white USB cable from the PC to the probe and the grey braided one to A, one verified 5 V charging port for B and C, and common ground. Leave the amplifiers disconnected during reset tests.

All GND tags join one reference. **The upper white cable carries 5 V from the powered hub to the center rails.** The lower breakout on the black cable takes 5 V from that rail, even with A off. Keep it away from the PC and other power sources. Leave A VIN and all three Vout pins open. See [supply and USB connections](#supply-and-usb-connections).

### What the close-ups show

| Part | Identification and visible orientation in the top view |
|---|---|
| Two round microphones | INMP441 pin pattern. On the full bench, L/R, WS, SCK run down the left column and GND, VDD, SD down the right. The chips and any passives face away. |
| Two purple amplifiers | MAX98357A. Both carry a 105 resistor (1 MΩ) and fitted capacitors. The left header reads VIN, GND, SD, GAIN, DIN, BCLK, LRC from top to bottom. Reverse this for the right amp. |
| Two black speakers | Small passive enclosed speakers. Each stays on its own amp. Impedance and power ratings are hidden. |
| Blue card socket | 3.3 V SPI microSD. Four 103 resistors (10 kΩ) and two capacitors are fitted. Use the printed header labels. |
| OLED | 0.96-inch I²C. R6 and R7 read 472 (4.7 kΩ). R11 appears populated at 0x78. Expect 7-bit address 0x3C. The exact controller is hidden. |
| Three-wire LED strip | The builder reports that 3.3 V data works. Use a 5 V supply. Start with one dim pixel. |
| USB parts | There are two green boards on the left. The upper one is the power inlet. The lower one reads V, D−, D+, G in the connector close-up. The visible side does not establish host support. The photos show the previous red hub. A self-powered hub now takes its place. The drawings show port functions. Check the actual hub labels for port locations. |
| Beside the probe | Likely barrel jack. Leave unused until its contacts, polarity, rating and input voltage are known. Check for shared rows with the Zero. |

**The photographed YD is 2022-V1.3.** Pin 40 reads Vout (VBUS) and pin 39 reads Vin (VSYS). The builder confirmed a diode between p40 and the USB-C socket on C. External pull-ups on the inter-board I²C bus are optional for a slow first trial.

## One image, three hardware roles

The same YD firmware reads two local jumpers at boot. **GP26 p31 is ID0. GP27 p32 is ID1.** Each input has an internal pull-up. A short wire to that board’s GND p28 reads low. An empty pin reads high. Use two taps on A’s p28 row. No external high connection is needed.

| YD and role | GP26 p31 | GP27 p32 | ID1 ID0 | Active functions in the application |
|---|---|---|---|---|
| A · main | GND | GND | 00 | PC USB device, PIO host, I²C controller, TDM clocks and D0, card, mic and speaker |
| B · black hub | GND | Open | 10 | USB device, I²C 0x31, D1, mic, OLED and pixels |
| C · powered hub | Open | GND | 01 | Native USB host, I²C 0x32, D2 and speaker |
| Diagnostic | Open | Open | 11 | UART and SWD only. Same fallback for disagreeing samples. |

**Before fitting the jumpers**, remove any other connections to these two YD pins. The earlier plan used them for C’s I²C. Move that whole bus to GP2 and GP3 on all three YDs. Load firmware that keeps the ID pins as inputs first. Power down for jumper changes. For tests with unfamiliar images, put 1 kΩ in series with each ground jumper to limit fault current.

### Common pin assignments

Use the same GPIO numbers everywhere. Leave an absent peripheral’s pins open. Only the I²C1 and TDM rows below connect across the three YDs. Other connections with the same GPIO number stay local.

| GPIO on each YD | Physical p | Function in GPIO order | Where fitted |
|---|---|---|---|
| GP0, GP1 | 1, 2 | UART0 TX, RX at 115200 | All, one pair per slot |
| GP2, GP3 | 4, 5 | I²C1 SDA, SCL | All three together |
| GP4–GP6 | 6, 7, 9 | TDM D0, D1, D2 | All, one writer per lane |
| GP7 | 10 | Reserved D3 input | Leave open on each YD |
| GP8, GP9 | 11, 12 | TDM BCLK, FS | All, A drives both |
| GP10–GP13 | 14–17 | SPI1 CLK, MOSI, MISO, CS | A microSD |
| GP14, GP15 | 19, 20 | Direct pixel data, reserve | B pixels. GP15 free on all |
| GP16, GP17 | 21, 22 | PIO USB D+ yellow, D− orange | A black hub |
| GP18, GP19 | 24, 25 | Local I²S BCLK, WS | Separate pair per board |
| GP20, GP21 | 26, 27 | Amp DIN out, mic SD in | A and C out, A and B in |
| GP22 | 29 | Reserved for amp mute | Leave open on all three |
| GP26, GP27 | 31, 32 | ID0, ID1 | All, local to each YD |
| GP28, GP29 | 34, 35 | I²C0 SDA, SCL | B OLED |

The shared [probe-hub-yd UF2](../artifacts/probe-hub-yd.uf2) reads the jumpers and supports [identity, reboot and BOOTSEL over UART](operations.md#yd-commands-over-uart). It leaves application outputs inactive. The table defines the hardware for the future miniMIDI drivers. Sample before enabling any driver. Reserve each TDM output until synchronized and keep every unused lane as an input.

## Supply and USB connections

[Print the five power sheets](bench-power.pdf) for the ground map (11), 3.3 V (12), 5 V (13), USB host paths (14) and fillable APC Key 25 load worksheet (15). Step numbers match the [checklist](bench-wires.csv).

**The hub replaces the red hub and the old bench supply.** The two new cables have different voltages. The new hub’s model, charging current and total USB output budget are unverified.

1. **119 · Brick to hub only.** Connect the matching 12 V, 2.5 A brick to the powered hub’s DC input. Its 30 W rating describes that input. Never apply 12 V to the breadboard, including the spare barrel jack.
2. **120 · One charging port to the white inlet.** Leave the hub’s upstream data cable unplugged. Verify that one power-only USB port supplies nominal 5 V at the end of the white cable before connecting the rail. Check that it stays on during startup and reset. If it needs a running host, C cannot start from that port. Use the original separate 5 V feed alone as a fallback. Never parallel outputs.
3. **061–062 · Upstream data to C.** Keep this cable separate from 120. Verify [host power on this link](#c-hosts-the-powered-hub) before plugging it in. Plug the headset adapter, miniMIDI Zero and APC into three **data ports**. [Dedicated charging ports](https://www.ti.com/lit/ds/symlink/tps2514.pdf#page=11) cannot carry their USB data.

**Two USB breakouts on the left.** At the upper white inlet, red V feeds the center +5 V rail (115) and black G connects to center GND (001). Only this inlet leaves D− and D+ open (116–117). The lower PIO USB breakout beside amp A takes its power from the same external rails (058, 118). A supplies the two data lines and a local ground reference (055–057). Rail tap positions in the drawing are illustrative. With power off, check rail continuity, polarity and the p39 landings on B and C.

**Join all grounds. Keep the positive supplies separate.** Unplug both PC leads and hub power before wiring. Connect the upper inlet’s USB ground to center GND first. Include the probe and A even though they take power from the computer. SWD, UART, I²C and TDM all need the same reference. Check continuity before attaching signal leads. Keep the connected boards powered together. See [Raspberry Pi’s separate-supply guidance](https://www.raspberrypi.com/documentation/microcontrollers/debug-probe.html).

| Steps | Ground connections |
|---|---|
| 001, 002, 004, 006, 009 | Black leads from the upper inlet G, A/B/C GND p38 and probe side GND meet at center GND. Route B and C returns with their VIN leads. |
| 010, 015, 020 | Center GND to debug GND on A (white), B (black) and C (grey). Keep each return near its SWD pair. |
| 036–038 | A, B and C GND p13 to R-a36, c36 and e36 respectively. Keep the return next to the TDM clock. |
| 057, 118 | Lower host breakout G to both A GND p23 and center GND (USB return). Both black wires share pad 4. |
| 066, 067, 072, 073 | Mic A GND to A p8, mic B GND to B p23. A black jumper joins each mic’s L/R pad to its own GND. |
| 096, 102 | Reader GND to A p18, OLED GND to B p18. |
| 078, 087, 106 | Strip black to center GND. Give each amp its own 5 V return when fitted. Keep speaker terminals isolated. |
| 108–110, 113 | Local p28 to the [low ID inputs](#one-image-three-hardware-roles) only after loading compatible firmware. |

| Supply | Connect to | Conditions |
|---|---|---|
| PC USB, white (008) | Probe USB-C | Leave its 5 V and 3V3 pins open. |
| PC USB, grey braided (054) | A native USB-C | Leave A VIN p39 open (003). |
| Center +5 V from one charging port (120, 115, 005, 007) | B VIN p39 and C VIN p39 | Check polarity and regulation first. Use one branch per board. Leave all Vout p40 pins open. Never bridge p39 to p40. |
| Center +5 V (058) | Lower breakout V, red | Supplies the black hub’s upstream VBUS. Keep PC +5 V separate. Return via 118. |
| A 3V3 p36 (065, 095) | Mic A VDD and microSD 3V3 | Check card write peaks. Skip optional pull-ups 028 and 032 for the internal pull-up trial. |
| B 3V3 p36 (071, 101) | Mic B VDD and OLED VCC | Check OLED supply order. Leave C p36 and all debug 3V3 pins open. Never join regulator outputs. |
| Center +5 V (105) | Strip input, blue | Includes strip idle current. Start with one dim pixel. |
| Optional 5 V branches (077, 086) | Amps A and C VIN | Use a separate rated, protected feed and return for each load only if there is measured capacity. |

**Check two current limits.** For the charging port, count B, C, the strip, the black hub and its loads, any host power switch on this branch and the amplifiers when fitted. Measure peak current and voltage at each load as you add branches. Leave margin for startup and audio peaks. Keep high currents off breadboard rails and YD headers.

For the whole hub, count the charging port load once plus the devices on the data ports and any other outputs. Check the hub’s specified combined limit. The white inlet uses only V and G, so never assume that a fast-charge rating applies. Leave the amps and their signal wires disconnected initially.

### A hosts B through the black hub

A connects to the PC with the grey braided cable (054). The builder confirmed the following connections after filming. Read the lower green breakout from top to bottom on the bench, or left to right with the socket below the pads.

| Lower pad | Wire | Connected to | Checklist |
|---|---|---|---|
| 1 · V | Red | External +5 V for black hub VBUS | 058 |
| 2 · D− | Orange | A GP17 p22 | 056 |
| 3 · D+ | Yellow | A GP16 p21 | 055 |
| 4 · G | Black | A GND p23 **and** external supply negative | 057, 118 |

**Data tested, electrical protection still unverified.** With the operator-confirmed external feed, A enumerated the VIA hub and exchanged MIDI with B on port 3. A direct red feed puts 5 V on the V pad even with A off. A passive breakout wired this way cannot switch VBUS off when unplugged. A [USB-C host should keep an empty socket unpowered](https://www.ti.com/document-viewer/lit/html/SSZT748/GUID-8EF72458-ECA3-4FF5-86B1-AFA60AEFF352). For a replacement or rewired setup, keep the hub disconnected until the source role on CC1/CC2, switched and current-limited VBUS and reverse-current protection are verified (059). If absent, use a host-capable interface with those features. Before connecting B (060), verify VBUS sensing and isolation with B powered at VIN. Do not feed B through two paths or let B supply the hub.

Keep the data pair short, equal and together. Optional 22 Ω series resistors near A can improve the [PIO USB](https://github.com/sekigon-gonnoc/Pico-PIO-USB) data pair. See [Type-C port control](https://www.ti.com/lit/ds/symlink/tusb320.pdf#page=21).

### C hosts the powered hub

**Keep VIN p39 and VOUT p40 separate.** On C, start at the lower left corner and count upwards. The first three pins are VOUT p40, VIN p39 and GND p38. The builder [confirmed a diode between p40 and the USB-C socket’s VBUS](yd-rp2040-usb-power.md). Leave p40 open. Repeat the [meter check](yd-usb-check.pdf) if C is replaced.

The powered hub supplies its peripherals from its own brick. This [specific hub worked with C’s native host](yd-rp2040-usb-power.md) while the operator reported no upstream VBUS feed. The charging lead at 120 powers C’s VIN. Other hubs can require an upstream VBUS source. Verify the USB source role, voltage under load, current limiting and protection against reverse current. A USB-C source must switch VBUS on attachment. Never feed power into a downstream port.

After checks 061–062, enumerate the hub on C with the data ports empty. Test the USB audio adapter and headset (063), second miniMIDI Zero (064) and **APC Key 25 on a spare port (114)** individually. Each uses its USB cable. The controller needs no GPIO wires. Check the model label. The [original APC Key 25](https://cdn.inmusicbrands.com/akai/attachments/apckey25/APC_Key_25_User_Guide.pdf#page=23) takes USB power. For the [MK2, Akai recommends a separately powered hub](https://support.akaipro.com/en/support/solutions/articles/69000833849-akai-pro-apc-key-25-mkii-how-to-download-install-and-setup-ableton-live-lite).

On this [USB 2.0 link](https://www.alsa-project.org/files/pub/datasheets/usb/usb_20.pdf#page=199), read each raw bMaxPower × 2 mA before enabling a peripheral. Confirm self-powered operation and check each request against both the data port rating and the shared budget.

## Probe and the shared connections

### Five leads per target

Read each row from the [Waveshare Zero](https://www.waveshare.com/w/upload/1/1f/900px-RP2040-Zero-details-7.jpg) to the indicated YD. The table gives **Zero GPIOs** for the [bench profile](operations.md#long-edge-wiring-and-yd-roles). The previous hub and sides images have different pin functions. Keep them idle on the new harness.

| Slot and YD | To debug CK | To debug IO | To YD GP1 RX p2 | From YD GP0 TX p1 | Debug GND to center GND |
|---|---|---|---|---|---|
| 1 · A | GP26 orange | GP27 yellow | GP28 green | GP29 blue | White |
| 2 · B | GP3 purple | GP2 blue | GP0 green | GP1 blue | Black |
| 3 · C | GP6 orange | GP7 yellow | GP4 green | GP5 blue | Grey |

**Clockwise from Zero GP0**, read down the right edge. GP0–7 are green, blue, blue, purple, green, blue, orange and yellow. Leave GP8, the short edge, rear pads, GP14 and GP15 free. Back up the left edge, GP26–29 are orange, yellow, green and blue. Leave 3V3 open, use black for GND and leave 5 V open. B’s blue GP1 is UART RX and its blue GP2 is SWDIO.

The YD debug headers read **GND, CK, IO, 3V3** on A and C, **3V3, IO, CK, GND** on B. The A and C plug order and ground colors follow the photos. Check them against the printed pins before first use. Leave debug 3V3 and RUN disconnected. Enable verified UART pairs at 115200 baud, 8N1.

### A three-way connection per breadboard row

Use the clear right-hand board, in the five holes **a–e to the left of its center gap**. Rows 33 and 34 carry I²C. Add **18 short jumpers** on rows 35–40 for TDM, three per color. With power off, check that the new strips are vacant and isolated from f–j, especially beside the amplifier and debug leads. If occupied, move the entire row together. Keep the clock and its ground close. Each table row is one electrical connection.

| Row · net | A to hole a | B to hole c | C to hole e | Extra connection or driver |
|---|---|---|---|---|
| 33 · SDA · blue | GP2 p4 | GP2 p4 | GP2 p4 | Optional 4.7 kΩ b33 to A 3V3 |
| 34 · SCL · green | GP3 p5 | GP3 p5 | GP3 p5 | Optional 4.7 kΩ b34 to A 3V3 |
| 35 · BCLK · orange | GP8 p11 | GP8 p11 | GP8 p11 | A drives directly |
| 36 · GND · black | GND p13 | GND p13 | GND p13 | Short signal return |
| 37 · FS · blue | GP9 p12 | GP9 p12 | GP9 p12 | A drives directly |
| 38 · D0 · yellow | GP4 p6 | GP4 p6 | GP4 p6 | A drives directly |
| 39 · D1 · white | GP5 p7 | GP5 p7 | GP5 p7 | B drives directly |
| 40 · D2 · grey | GP6 p9 | GP6 p9 | GP6 p9 | C drives directly |
| 41 · spare | — | — | — | Leave empty. No D3 wires. |

**Why three data lines?** The [miniMIDI transport](../../../docs/firmware-research/08-tdm-peer-transport.md#one-frame-four-lanes) provides four lanes for expansion. Here A sends on D0, B on D1 and C on D2. All three boards listen to all three lanes. Each lane carries multiple time slots, so stereo and messages can share a lane. A supplies BCLK and frame sync separately. The probe and the USB devices use no TDM lanes.

**Leave each YD GP7 (p10) open.** Steps 051–053 are reminders. Keep Zero GP7 connected to C’s SWDIO. The [PIO sketch](bench-budget.pio) samples GP4–GP7 together so eight groups of four bits fit a 32-bit word. With D3 omitted, the receiving firmware should keep GP7 as an input with its own [weak pull-down](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html#gpio_pull_down) on each YD and discard bit 3 from each group. This preserves the [four-bit packing](https://datasheets.raspberrypi.com/pico/raspberry-pi-pico-c-sdk.pdf#page=52) without a fourth jumper per board.

**First I²C trial at 50 kHz.** In the I²C1 application, enable internal pull-ups on GP2 and GP3 on all three YDs. Keep the bus open-drain. A addresses B at 0x31 and C at 0x32. The UART fixture leaves this bus inactive.

The [50–80 kΩ internal pulls](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf#page=593) give about 17–27 kΩ per line in parallel. [Reset restores pull-downs](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf#page=293). For dependable independent resets or if rise time exceeds 1 µs, fit the two resistors above. Never connect either signal directly to 3V3.

Start TDM slowly. A starts the clocks. Enable each data output only after synchronization and keep the other boards’ pins on that row as inputs. Keep the wires short. If edges ring at full speed, try 33 Ω in series next to each affected output. See the [RP2040 pin functions](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf#page=14) and [I²C pull-up calculation](https://www.ti.com/lit/an/slva689/slva689.pdf).

## Microphones and speakers

**Three local I²S links.** A generates one pair of clocks for its microphone and amplifier. B generates another pair for its microphone, C another pair for its amplifier. Keep all three pairs separate from each other and from rows 35 and 37. The local format is Philips I²S at 48 kHz, two 32-bit slots, 3.072 MHz bit clock, MSB one clock after WS changes.

**White carries the left/right clock.** It connects GP19 to WS on the mic and LRC on the amp. The mic’s separate L/R pad selects its channel. Both microphones have a black jumper from L/R to their own GND (067 and 073). On A, share the orange and white clocks between the two modules and keep the two yellow data wires separate.

### Round microphones

Use left mic A below the probe and right mic B below the black-cabled YD. Both use the left slot on their own links. Keep the acoustic ports clear. Identify pins by silk before connecting.

| Mic pad | Left mic → A | Right mic → B |
|---|---|---|
| VDD | A 3V3 p36 | B 3V3 p36 |
| GND | A GND p8 | B GND p23 |
| L/R · black | Mic A GND | Mic B GND |
| SCK · orange | A GP18 p24, also amp A BCLK | B GP18 p24 |
| WS · white | A GP19 p25, also amp A LRC | B GP19 p25 |
| SD · yellow | A GP21 p27 input | B GP21 p27 input |

Both I²S microphones have the expected labels. Their hidden faces prevent checking the bias resistor and capacitor. The [INMP441 data sheet](https://product.tdk.com/system/files/dam/doc/product/sw_piezo/mic/mems-mic/data_sheet/inmp441.pdf#page=8) specifies 100 nF supply bypass and a 100 kΩ pull-down on SD when the mic releases the data pin. Use the module parts if present. A weak input pull-down in firmware can help for initial capture. Read the left slot only.

Keep the mic on local 3.072 MHz clocks with 64 clocks per frame. The proposed 12.288 MHz TDM bit clock exceeds the microphone’s limit.

### Purple MAX98357A amplifier boards

| Amp terminal | Left amp · A | Right amp · C |
|---|---|---|
| VIN and GND | Protected 5 V and return | Protected 5 V and return |
| BCLK · orange | A GP18 p24 | C GP18 p24 |
| LRC / LRCLK · white | A GP19 p25 | C GP19 p25 |
| DIN · yellow | A GP20 p26 | C GP20 p26 |
| SD / MODE | Leave open. A GP22 p29 stays free. | Leave open. C GP22 p29 stays free. |
| GAIN | Leave open | Leave open |
| + and − screw terminals | Left speaker + and − | Right speaker + and − |

**Mic SD is data. Amp SD selects the channel and shutdown mode.** The 105 marking is consistent with the normal 1 MΩ pull-up to VIN. At 5 V this typically selects the stereo average. Open GAIN typically gives +9 dB. Begin with the same mono sample in both slots so either selection reproduces the intended signal. See the [breakout defaults](https://learn.adafruit.com/adafruit-max98357-i2s-class-d-mono-amp/pinouts).

**Leave each speaker across its own + and − terminals.** Neither output goes to ground, the other speaker, a headset or a line input. Check any known load and power information. Jill’s current speakers are unmarked. Follow the [authorized low-level procedure](../../environment/BENCH.md#acoustic-trial) during the open audio window. Start with silence and bring up valid clocks together. Never infer a continuous power rating from the trial.

This setup gives no guaranteed reset mute. Send silence before stopping clocks. Stop BCLK and LRC together. Leave amps and their signal wires disconnected for reset tests until mute control is available. If reset mute is needed later, GP22 remains reserved. See the [MAX98357A data sheet](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX98357A-MAX98357B.pdf#page=17).

## Card, display and strip

### Blue microSD reader to A

The blue reader sits on the **left edge between the white power inlet and amplifier A**. The card slides in from the left. Read the six pads from top to bottom with the header facing inwards. The four middle leads carry SPI1. Trace both orange wires before powering up. **3V3 is the top pad and CLK is the fourth.**

| Reader | Wire | Board A | Notes |
|---|---|---|---|
| 3V3 | Orange | 3V3 p36 | Check available current. Never 5 V. |
| CS | White | GP13 p17 | Software chip select, idle high |
| MOSI | Yellow | GP11 p15 | SPI1 TX to card DI / CMD |
| CLK | Orange | GP10 p14 | SPI1 SCK |
| MISO | Blue | GP12 p16 | SPI1 RX from card DO / DAT0 |
| GND | Black | GND p18 | Short return alongside SPI |

Use the reader’s four 10 kΩ resistors and two fitted capacitors for initial tests. The photo cannot confirm which pins each resistor serves. Start at ≤400 kHz for initialization. Test a scratch card at 4 MHz and check 3V3 at the socket during writes. If the voltage dips, use a dedicated 3.3 V regulator instead of A’s p36, with common ground. Never join regulator outputs. See [card supply demand](https://learn.adafruit.com/adafruit-micro-sd-breakout-board-card-tutorial/look-out) and [SD pull-ups](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/sd_pullup_requirements.html).

### OLED to B

Read down the left edge of the display. **Blue SDA goes to B GP28 p34** and **grey SCL goes to B GP29 p35**. The orange VCC and black GND leads follow. Check their far ends against B 3V3 p36 and B GND p18. This is the local I²C0 bus. The shared I²C1 bus still uses blue GP2 and green GP3. Check each contact is isolated from its neighbors and the long power rails. R6 and R7 carry 472 markings, consistent with onboard 4.7 kΩ pull-ups. Skip duplicate resistors.

R11 at 0x78 appears populated and R12 at 0x7A appears empty. The printed values include the write bit. Start with the 7-bit address **0x3C** and check 0x3D if needed. Scan at 100 kHz. Test the first and last columns. A scan alone cannot distinguish the controller. See [SSD1306 addressing](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf#page=19).

### Addressable strip on B

| Strip pin | Connection |
|---|---|
| +5 V | Blue to center +5 V (105) |
| GND | Black to center GND (106) |
| DIN | White from B GP14 p19, direct 3.3 V data (107) |
| DOUT | Leave open |

Use 3.3 V data as reported for this strip, with a 5 V supply. Start with one dim pixel and walk the strip. If flicker occurs, check power at the strip, ground and lead length first. Keep 5 V away from YD GPIOs.

Before increasing brightness, use a rated feed and return and check the remaining charging port capacity. For higher brightness, local bulk capacitance and a 330 Ω resistor at DIN are useful precautions. If a replacement strip requires 5 V data, use a suitable AHCT buffer. See [pixel wiring](https://learn.adafruit.com/adafruit-neopixel-uberguide/best-practices).

## Bring-up and test coverage

### Additional parts for the first tests

| Test | What to fit |
|---|---|
| SWD, UART and IDs | Existing powered boards, common ground and direct jumpers. Use the bench probe build. |
| Shared I²C | Try internal pulls on all three targets. Keep two 4.7 kΩ resistors handy for reliability. The OLED is on its own bus. |
| TDM, audio and storage | Begin with direct short connections and the parts already fitted to each module. Check mic bypassing and card supply. Disconnect amps for reset tests. |
| LEDs | B GP14 to DIN. The strip shares the charging port with B and C. |
| USB hubs | Confirm powered host ports independently. Test USB data only after verifying the host power paths. |

### Test sequence

1. With power removed, check ground continuity, row isolation, supply polarity, USB backfeed paths and speaker labels. Follow the [bench changeover](operations.md#long-edge-wiring-and-yd-roles) before enabling SWD or UART. Keep the amps off and both hub data paths disconnected. Check for grounded ID pins before starting any unknown firmware. If the shared YD image is not installed yet, load it over SWD.
2. Fit the jumpers with power off. Power up and run `probe uart N on` and `probe yd N id` for each slot. Expect A, B and C respectively. Run `probe yd N reboot` and recheck the same UID after restart. Steps 3–7 need application drivers.
3. Scan for B and C from A, then scan the OLED from B. Read a scratch card, verify a new test file and check operation with the card removed. Run the pixel walk. Avoid writing to existing files.
4. Check each local I²S link. Capture a tap on each mic independently. Verify low-level output on A, then C, then send silence before stopping the clocks. Use headphones only on the USB adapter.
5. Send slow counted test frames with A sourcing BCLK and frame sync and all receivers listening. Arm D0, then D1 and D2 one at a time. Check sequence, CRC, word order and reset recovery. Leave D3 unwired.
6. Aim for 48 kHz × 8 × 32 = 12.288 MHz TDM. Test left and right PCM16 in the upper halves of slots 0 and 1 on each active lane and tagged messages in the lower halves. Keep other slots zero initially. Track local I²S timing against A or compensate drift. Measure errors before treating breadboard speed as established.
7. Test PC ⇄ A and A → black hub → B, then C → powered hub → headset audio, miniMIDI Zero and APC Key 25. Check key and pad releases and knob messages. Keep the two MIDI sources distinct during audio playback. Route B mic audio to C and A, log to the card, vary OLED and pixel traffic, and interrupt one target at a time. Confirm MIDI note releases and no stuck speaker output.

### Firmware boundary

Use one shared pin map and select peripherals by role. Reserve GP0/1 on each YD for UART0 and leave GP15 free for the [early RP2040 USB workaround](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/pico_fix/rp2040_usb_device_enumeration/rp2040_usb_device_enumeration.c). A uses GP16/17 in [DPDM order](https://github.com/sekigon-gonnoc/Pico-PIO-USB/blob/0.7.3/src/pio_usb_configuration.h). Budget a full PIO block and DMA channel for that host. The [offline PIO sketch](bench-budget.pio) assembles to 20 of 32 instruction words and uses three of four state machines in PIO1. At 120 MHz its TDM and local I²S loops both yield 48 kHz assuming uninterrupted DMA. Synchronization, DMA load and simultaneous USB operation remain untested.

This setup covers digital audio, USB roles, control, status and storage. It does not duplicate the stack multiplexers, ID EEPROMs, analog codec, DIN/TRS MIDI electronics or every physical control. Treat board-to-board lane sharing by multiple transmitters as a later electrical qualification. See the [common breadboard maps](../../../firmware/breadboard-builds.md) and [native USB host test](../../usb-descriptors/USB-HOST.md).
