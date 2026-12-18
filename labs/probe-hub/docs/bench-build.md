# miniMIDI development bench wiring

[Pin chart in photo orientation](bench-pinout.svg) · [Wire checklist](bench-wires.csv) · [Signal diagram](bench.svg) · [Probe pin table](wiring.md)

## Read the boards as they sit

Use the first close-up, component side up, white USB cable at upper left. Use the Zero **sides** firmware and one shared **yd** test image. The letters describe roles. Slots 1, 2 and 3 below are proposed physical assignments. The probe still checks the commissioned target IDs. No three-board wiring or operation has been verified.

| Position in photo 1 | Board and proposed slot | Native USB | Local parts |
|---|---|---|---|
| Upper left | Waveshare RP2040-Zero probe | PC, white | SWD and three UARTs |
| Upper right | B · YD-RP2040 · 2 | Device on black hub | Right mic, OLED, pixels |
| Lower left | A · YD-RP2040 · 1 | PC, orange | Left mic and amp, card, PIO host |
| Lower right | C · YD-RP2040 · 3 | Host for red hub | Right amp, USB audio and miniMIDI Zero |

**GP means GPIO. p means physical header position.** B faces up. Its left edge reads p1 to p20 from top to bottom. A and C face down. Their left edges read p21 to p40 and right edges p20 to p1. In photo 5 the top row is B then C, the bottom row is probe then A. Use the [YD pinout](https://github.com/initdc/YD-RP2040/blob/master/YD-2040-PIN.png) and the silk on the actual unit.

### What the markings support

| Part | Identification and visible orientation in photo 1 |
|---|---|
| Two round microphones | Likely INMP441 I²S MEMS. Both have L/R, WS, SCK down the left column and GND, VDD, SD down the right. The chips face away. |
| Two purple amplifiers | Marked MAX98357A. Left header from top down reads VIN, GND, SD, GAIN, DIN, BCLK, LRC. The right header runs in reverse. |
| Two black speakers | Small passive enclosed speakers, one per amp. Impedance, power rating and model are unreadable. Check the backs or listing. |
| Blue card socket | 3.3 V SPI microSD / TF breakout. Top down reads 3V3, CS, MOSI, CLK, MISO, GND. Card make, capacity and board brand unknown. |
| OLED and strip | Four-pin OLED, likely 0.96-inch 128 × 64 SSD1306. Three-wire strip, likely WS2812B-compatible. I count 22 visible pixels. Check the voltage and DIN arrow. |
| USB parts | Green USB-C breakout, possibly the [Teansic B0B4J5NJ2Y in inventory](../../../hardware/inventory.md). Black hub looks like Inateck. Red hub, USB sound adapter, headset lead and second RP2040-Zero. The UGREEN marking is on the lead. Read USB IDs to identify the controllers. |
| Beside the probe | Likely DC barrel jack. Leave unused until its contacts, polarity, rating and input voltage are known. Check for shared rows with the Zero. |

The original miniMIDI reference folder includes INMP441, MAX98357A/B, SSD1306 and WS2812B data sheets. Its display defaults are 128 × 64 at 0x3C. It used 23 LEDs. These clues support the choices above but cannot identify concealed chips. Read the display and strip labels before connecting power.

## One image, three hardware roles

The same YD firmware reads two local jumpers at boot. **GP26 p31 is ID0. GP27 p32 is ID1.** Each input has an internal pull-up. A short wire to that board’s GND p28 reads low. An empty pin reads high. Use two taps on A’s p28 row. No external high connection is needed.

| YD and role | GP26 p31 | GP27 p32 | ID1 ID0 | Active functions in the application |
|---|---|---|---|---|
| A · main | GND | GND | 00 | PC USB device, PIO host, I²C controller, TDM clocks and D0, card, mic and speaker |
| B · black hub | GND | Open | 10 | USB device, I²C 0x31, D1, mic, OLED and pixels |
| C · red hub | Open | GND | 01 | Native USB host, I²C 0x32, D2 and speaker |
| Diagnostic | Open | Open | 11 | UART and SWD only. Same fallback for disagreeing samples. |

**Before fitting the jumpers**, remove any other connections to these two YD pins. The earlier plan used them for C’s I²C. Move that whole bus to GP2 and GP3 on all three YDs. Load firmware that keeps the ID pins as inputs first. Power down for jumper changes. For tests with unfamiliar images, put 1 kΩ in series with each ground jumper to limit fault current.

### Common pin assignments

Use the same GPIO numbers everywhere. Leave an absent peripheral’s pins open. Only the I²C1 and TDM rows below connect across the three YDs. Other connections with the same GPIO number stay local.

| GPIO on each YD | Physical p | Function in GPIO order | Where fitted |
|---|---|---|---|
| GP0, GP1 | 1, 2 | UART0 TX, RX at 115200 | All, one pair per slot |
| GP2, GP3 | 4, 5 | I²C1 SDA, SCL | All three together |
| GP4–GP7 | 6, 7, 9, 10 | TDM D0, D1, D2, D3 | All, one writer per active lane |
| GP8, GP9 | 11, 12 | TDM BCLK, FS | All, A drives both |
| GP10–GP13 | 14–17 | SPI1 CLK, MOSI, MISO, CS | A microSD |
| GP14, GP15 | 19, 20 | Pixel data via U1, reserve | B pixels. GP15 free on all |
| GP16, GP17 | 21, 22 | PIO USB D+, D− | A black hub |
| GP18, GP19 | 24, 25 | Local I²S BCLK, WS | Separate pair per board |
| GP20, GP21 | 26, 27 | Amp DIN out, mic SD in | A and C out, A and B in |
| GP22 | 29 | Amp enable via U1 | A and C |
| GP26, GP27 | 31, 32 | ID0, ID1 | All, local to each YD |
| GP28, GP29 | 34, 35 | I²C0 SDA, SCL | B OLED |

The shared **probe-hub-yd** image reads the jumpers and answers a UART query. It leaves application outputs inactive. The table defines the hardware for the future miniMIDI drivers. Sample before enabling any driver. Reserve each TDM output until synchronized and keep every unused lane as an input.

## Supply and USB connections

**Power everything down before changing wires.** Use a common ground block and separately protected branches of a regulated 5 V supply. Run high-current feeds and returns directly from the distribution block. Keep them off the breadboard rails and probe. Keep grounds connected and boards powered together during testing. Every RP2040 uses 3.3 V logic. Read each checklist row in full. A listed part goes between the endpoints. Never bridge it with a jumper.

| From | Connect to | Conditions |
|---|---|---|
| PC USB, white | Probe USB-C | Probe GND to common GND. Leave its 5 V and 3V3 pins open. |
| Each YD supply branch | VIN p39 and GND p38 | Check diode isolation first. Leave VOUT p40 and debug 3V3 open. |
| A 3V3 p36 | Mic A and two shared bus pull-ups | B p36 feeds mic B and OLED. C p36 stays open. Never join regulator outputs. |
| Dedicated 3.3 V regulator | Card reader only | Feed the regulator from 5 V. Choose ≥0.5 A and common return. |
| Separate 5 V branches | Each amp, U1, strip, each host power stage | Check total load, branch limits, connector ratings and voltage at each load. |

The [YD V1.1 circuit](https://iot-kmutnb.github.io/blogs/rpi-rp2040/images/yd_2040_v1.1_schematic.pdf) combines VIN and USB VBUS through diodes. Only use VIN alongside USB after checking that isolation on the actual revision. Otherwise run A from PC USB and B from its hub alone, provided they stay powered. Never parallel independent 5 V outputs. For 22 pixels budget [1.32 A at 60 mA each](https://learn.adafruit.com/adafruit-neopixel-uberguide/powering-neopixels). Allow another 1 A per amp as a planning margin, then add all boards, hubs and USB loads. Start dim and muted.

### A hosts B through the black hub

Orange PC cable to A native USB. Use **A GP16 p21 → 22 Ω → D+**, **A GP17 p22 → 22 Ω → D−** and **A p23 → G** at the green connector. Put both resistors near A. Keep the pair short, equal and together. Use the D+ and D− markings or verify continuity to the contacts. Plug B into a downstream port of the black hub.

**Leave green V open until verified.** Four pins alone do not prove a USB-C host port. For a bus-powered hub use a USB 2.0 Type-C source board with host CC detection and switched, current-limited VBUS. Feed protected 5 V and ground to its power input. Route D+, D− and G as above. If the green board lacks that circuit, replace it for this test. Never feed an unknown V pad from A. A separately powered hub can use the data-only path only if it supports that connection.

### C hosts the red hub

The red USB-C plug appears seated in C. The loose USB-A piece appears to be its tethered adapter. **VIN on C cannot source USB VBUS on V1.1.** Use a USB 2.0 host power injector that blocks upstream VBUS, keeps D−, D+ and GND continuous and supplies protected 5 V on the hub side. Use the appropriate passive data adapter from C and the red hub’s USB-A adapter if needed.

| USB-A socket facing red hub | Connection inside the injector |
|---|---|
| 1 VBUS · 2 D− · 3 D+ · 4 GND | 1 to switched 5 V only, 2 to C USB D−, 3 to C USB D+, 4 to C GND and supply return. No GPIO wires. |

Use one upstream path. Avoid simple Y power leads. Connect the sound adapter and headset to one downstream port and the miniMIDI Zero to another. With power off, check VBUS isolation. Verify the 5 V output on the hub side before plugging in the hub. See [RP2040 USB host power](https://datasheets.raspberrypi.com/rp2040/hardware_design_with_rp2040.pdf#page=19), [USB-C port control](https://www.ti.com/lit/ds/symlink/tusb320.pdf) and [PIO USB](https://github.com/sekigon-gonnoc/Pico-PIO-USB/tree/0.7.3).

## Probe and the shared connections

### Five leads per target

Read each row from the [Waveshare Zero](https://www.waveshare.com/w/upload/1/1f/900px-RP2040-Zero-details-7.jpg) to the indicated YD. The table body gives **probe pins**. **Use the sides profile.** Update the original hub firmware before connecting slots 2 and 3. Only slot 1 is unchanged.

| Slot and YD | To debug CK | To debug IO | To YD GP1 RX p2 | From YD GP0 TX p1 | Return |
|---|---|---|---|---|---|
| 1 · A | GP2 | GP3 | GP4 TX | GP5 RX | Probe GND to debug GND |
| 2 · B | GP6 | GP7 | GP0 TX | GP1 RX | Probe GND to debug GND |
| 3 · C | GP26 | GP27 | GP28 TX | GP29 RX | Probe GND to debug GND |

The right edge carries GP0–GP7. On the left use GND and GP29–GP26. Leave the underside and short edge free. Only the Zero’s GP26 and GP27 go to C’s debug header. The YD debug headers read **GND, CK, IO, 3V3** on A and C, **3V3, IO, CK, GND** on B. Leave debug 3V3 and RUN disconnected. Enable verified UART pairs at 115200 baud, 8N1.

### A three-way connection per breadboard row

Use the clear right-hand board, in the five holes **a–e to the left of its center gap**. I suggest rows 33–41 between mic B and C. Check that the strips are vacant and isolated from f–j before use, especially beside the amplifier and protruding debug leads. If occupied, move the entire row together. Keep the clock and its ground close. Each table row is one electrical connection.

| Row · net | A to hole a | B to hole c | C to hole e | Extra connection or driver |
|---|---|---|---|---|
| 33 · SDA | GP2 p4 | GP2 p4 | GP2 p4 | b33 via 4.7 kΩ to A 3V3 |
| 34 · SCL | GP3 p5 | GP3 p5 | GP3 p5 | b34 via 4.7 kΩ to A 3V3 |
| 35 · BCLK | GP8 p11 | GP8 p11 | GP8 p11 | A drives via 33 Ω |
| 36 · GND | GND p13 | GND p13 | GND p13 | Short signal return |
| 37 · FS | GP9 p12 | GP9 p12 | GP9 p12 | A drives via 33 Ω |
| 38 · D0 | GP4 p6 | GP4 p6 | GP4 p6 | A drives via 33 Ω |
| 39 · D1 | GP5 p7 | GP5 p7 | GP5 p7 | B drives via 33 Ω |
| 40 · D2 | GP6 p9 | GP6 p9 | GP6 p9 | C drives via 33 Ω |
| 41 · D3 | GP7 p10 | GP7 p10 | GP7 p10 | All inputs. 10 kΩ b41 to b36 |

Put each 33 Ω resistor at the transmitting board. These are starting values for edge damping. They cannot resolve contention. Leave every other pin on the same TDM net as an input. Start with all transmitters released. On I²C1 use open-drain mode at 100 kHz, A as controller and B and C at proposed 7-bit addresses **0x31 and 0x32**. Fit one set of pull-ups. Check rise time before increasing speed.

The four consecutive data GPIOs on each YD let one PIO state machine sample all lanes together. This follows the [miniMIDI peer transport](../../../docs/firmware-research/08-tdm-peer-transport.md) with one writer per active lane. See the [RP2040 pin functions](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf#page=14) and [I²C pull-up calculation](https://www.ti.com/lit/an/slva689/slva689.pdf).

## Microphones, speakers and mute control

**Three local I²S links.** A generates one pair of clocks for its microphone and amplifier. B generates another pair for its microphone, C another pair for its amplifier. Keep all three pairs separate from each other and from rows 35 and 37. The local format is Philips I²S at 48 kHz, two 32-bit slots, 3.072 MHz bit clock, MSB one clock after WS changes.

### Round microphones

Use left mic A below the probe and right mic B below the black-cabled YD. Both use the left slot on their own links. Keep the acoustic ports clear. Identify pins by silk before connecting.

| Mic pad | Left mic → A | Right mic → B |
|---|---|---|
| VDD | A 3V3 p36 | B 3V3 p36 |
| GND and L/R | Both to GND | Both to GND |
| SCK | A GP18 p24, also amp A BCLK | B GP18 p24 |
| WS | A GP19 p25, also amp A LRC | B GP19 p25 |
| SD, mic data out | A GP21 p27 input | B GP21 p27 input |

Fit 100 nF between VDD and GND and 100 kΩ from SD to GND at each mic if absent. For an INMP441 the 12.288 MHz TDM bit clock exceeds the 3.2 MHz maximum. It also needs exactly 64 clocks per stereo frame. See [TDK INMP441](https://product.tdk.com/system/files/dam/doc/product/sw_piezo/mic/mems-mic/data_sheet/inmp441.pdf) and [pin and timing tables](https://auth.solderable.dev/source/xKEcQN1oxpFN).

### Purple MAX98357A amplifier boards

| Amp terminal | Left amp · A | Right amp · C |
|---|---|---|
| VIN and GND | Protected 5 V and return | Protected 5 V and return |
| BCLK | A GP18 p24 | C GP18 p24 |
| LRC / LRCLK | A GP19 p25 | C GP19 p25 |
| DIN | A GP20 p26 | C GP20 p26 |
| SD / MODE | U1 p6, controlled by A GP22 p29 | U1 p8, controlled by C GP22 p29 |
| GAIN | 100 kΩ to this amp’s VIN | 100 kΩ to this amp’s VIN |
| + and − screw terminals | Left speaker + and − | Right speaker + and − |

**Mic SD is data. Amp SD is shutdown and channel selection.** U1 drives it low for mute and high for the left channel. Check for hard straps before connecting SD or GAIN. With the standard circuit the 100 kΩ gain resistor gives +3 dB. Fit 10 µF and 100 nF in parallel near each VIN if missing. The 3.3 V I²S outputs connect directly to the amp inputs.

**Leave each speaker across its own + and − terminals.** Neither output goes to ground, the other speaker, a headset or a line input. Confirm a suitable moving-coil speaker rated at least 4 Ω and check its power rating before playing audio. Begin with gain set as above, valid clocks and silence, then unmute at low digital volume. Mute before stopping clocks. Never keep BCLK running after losing LRC.

**Jumper-only audio option.** For a supervised test of an unstrapped MAX98357A board without U1, omit the enable wires, connect SD only to that amp’s VIN and leave GAIN open (+9 dB). Start with silence. This loses reset mute. Use the buffered plan for unattended tests.

See [MAX98357A data sheet](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX98357A-MAX98357B.pdf), [mode and gain tables](https://auth.solderable.dev/source/mhpXjXShzode) and [mono breakout pinout](https://learn.adafruit.com/adafruit-max98357-i2s-class-d-mono-amp/pinouts).

## Card, display, strip and buffer

### Blue microSD reader to A

Use SPI1 on A’s inner edge. The order below is top to bottom on the blue module in photo 1. Its six-pin header sits beside B but the data and storage belong to A.

| Reader | Connect to | Notes |
|---|---|---|
| 3V3 | Dedicated 3.3 V regulator OUT | 100 nF and 10 µF near socket. Never 5 V. |
| CS | A GP13 p17 | Software chip select, idle high |
| MOSI | A GP11 p15 | SPI1 TX to card DI / CMD |
| CLK | A GP10 p14 | SPI1 SCK |
| MISO | A GP12 p16 | SPI1 RX from card DO / DAT0 |
| GND | Regulator return and common GND | Short return alongside SPI |

Check for 10 kΩ pull-ups to the reader’s own 3V3 on CS, MOSI and MISO. Fit missing ones. Check that the module takes care of unused DAT1 and DAT2, which the header does not expose. Start at ≤400 kHz for initialization, then try 4 MHz. Check [card supply demand](https://learn.adafruit.com/adafruit-micro-sd-breakout-board-card-tutorial/look-out) and [SD pull-ups](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/sd_pullup_requirements.html).

### OLED to B

Use **B GP28 p34 → SDA**, **B GP29 p35 → SCL**, **B p36 → VCC** for a verified 3.3 V module and GND to common GND. Glare hides the supply order. Read the rear labels before applying power. If the board lacks pull-ups, add 4.7 kΩ from each line to B 3V3. Scan I²C0 at 100 kHz for 0x3C and 0x3D. A scan cannot distinguish SSD1306 and SH1106. Test the first and last columns. See [OLED wiring](https://learn.adafruit.com/monochrome-oled-breakouts/circuitpython-wiring).

### U1 and the addressable strip

Use a **SN74AHCT125N, DIP-14** across the left board’s center gap in free rows 20–26. Point the notch toward the probe, p1 at top left and p14 top right. Use common ground and the same protected 5 V logic supply for U1 and the amp control circuit. Check both amp SD pins can be externally driven.

| U1 pins | Wiring |
|---|---|
| 14, 7 | p14 to 5 V, p7 to GND. Fit 100 nF directly across them. |
| 1, 4, 10 | Ground all three active-low channel enables. |
| 2 → 3 | B GP14 p19 → p2. p3 → 330 Ω at first pixel → DIN. |
| 5 → 6 | A GP22 p29 → p5. p6 → left amp SD. |
| 9 → 8 | C GP22 p29 → p9. p8 → right amp SD. |
| 2, 5, 9 | One 10 kΩ pull-down from each input to ground for quiet resets. |
| 12, 13, 11 | p12 to GND, p13 to 5 V, p11 open. |

Check the strip’s supply markings and input arrow. For a 5 V strip, feed +5 V and return directly, with 1,000 µF rated ≥6.3 V across the input, positive to +5 V. Leave DOUT open. Start with one dim red pixel, then walk the strip to verify count and color order. See [TI buffer](https://www.ti.com/lit/ds/symlink/sn74ahct125.pdf), [DIP pin table](https://auth.solderable.dev/source/PmJ8ol542lCU) and [pixel wiring](https://learn.adafruit.com/adafruit-neopixel-uberguide/best-practices).

## Bring-up and test coverage

### Additional parts for the complete build

| Set | Provision |
|---|---|
| Supply | Regulated 5 V distribution with individual protection and adequate returns, 3.3 V card regulator, two host power paths as described above |
| Logic | 1 × SN74AHCT125N, 2 × 22 Ω for PIO USB, 5 × 33 Ω for TDM, 1 × 330 Ω for DIN |
| Pulls and straps | 2 × 4.7 kΩ for shared I²C plus up to 2 for OLED, 4 × 10 kΩ for U1 and D3 plus up to 3 for card, 2 × 100 kΩ for GAIN plus up to 2 for mics |
| Capacitors | 1 × 100 nF for U1, 1 × 1,000 µF for strip, 100 nF per mic and 100 nF + 10 µF per amp and card where needed |

**If you only have plain jumpers**, start with power, ground, the probe, crossed UARTs and the ID checks. Leave external loads and host VBUS off until their supporting parts are fitted. The audio page gives a supervised jumper option. Fit the shared I²C pull-ups before relying on its timing. Do not bypass the supply protections or level buffer.

### Test sequence

1. With power removed, check ground continuity, row isolation, supply polarity, USB backfeed paths and speaker labels. Update the Zero to the sides build first. Check each target identity, then flash probe-hub-yd.elf via SWD with ID jumpers and peripherals disconnected.
2. With power off fit the jumpers. Power up and run probe uart N on and probe role N for each slot. Expect A, B and C respectively. Reset and recheck each board. Steps 3–7 need application drivers.
3. Scan for B and C from A, then scan the OLED from B. Read a scratch card, verify a new test file and check operation with the card removed. Run the pixel walk. Avoid writing to existing files.
4. Check each local I²S link. Capture a tap on each mic independently. Verify low-level output on A, then C, then mute on reset. Use headphones only on the USB adapter.
5. Send slow counted test frames with A sourcing BCLK and frame sync and all receivers listening. Arm D0, then D1 and D2 one at a time. Check sequence, CRC, word order and reset recovery. D3 stays quiet.
6. Aim for 48 kHz × 8 × 32 = 12.288 MHz TDM. Test left and right PCM16 in the upper halves of slots 0 and 1 on each active lane and tagged messages in the lower halves. Keep other slots zero initially. Track local I²S timing against A or compensate drift. Measure errors before treating breadboard speed as established.
7. Test PC ⇄ A and A → black hub → B, then C → red hub → headset audio and miniMIDI USB. Route B mic audio to C and A, log to the card, vary OLED and pixel traffic, and interrupt one target at a time. Confirm MIDI note releases and no stuck speaker output.

### Firmware boundary

Use one shared pin map and select peripherals by role. Reserve GP0/1 on each YD for UART0 and leave GP15 free for the [early RP2040 USB workaround](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/pico_fix/rp2040_usb_device_enumeration/rp2040_usb_device_enumeration.c). A uses GP16/17 in [DPDM order](https://github.com/sekigon-gonnoc/Pico-PIO-USB/blob/0.7.3/src/pio_usb_configuration.h). Budget a full PIO block and DMA channel for that host. The [offline PIO sketch](bench-budget.pio) assembles to 20 of 32 instruction words and uses three of four state machines in PIO1. At 120 MHz its TDM and local I²S loops both yield 48 kHz assuming uninterrupted DMA. Synchronization, DMA load and simultaneous USB operation remain untested.

This setup covers digital audio, USB roles, control, status and storage. It does not duplicate the stack multiplexers, ID EEPROMs, analog codec, DIN/TRS MIDI electronics or every physical control. Treat board-to-board lane sharing by multiple transmitters as a later electrical qualification. See the [common breadboard maps](../../../firmware/breadboard-builds.md) and [native USB host test](../../usb-descriptors/USB-HOST.md).
