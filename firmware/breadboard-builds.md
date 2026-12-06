# Breadboard builds for miniMIDI v2

![Board chooser showing the RP2040-Zero for USB device bring-up, YD-RP2040 for add-ons, and headered Pico 2 for the RP2350A reference build](assets/breadboard-board-chooser.png)

**USB only is the minimum usable miniMIDI v2.** Use the board's native USB connector and a data cable. The same application should run on the Zero, YD and Pico 2, starting with a built-in patch and using internal memory for processing.

The wiring maps are based on the linked board and breakout documentation. Firmware implementation and bench testing are pending.

## Build variants

![USB-only and add-on wiring. A computer connects directly to the board. Optional modules are an OLED and buttons, stereo audio, microSD, an RGB matrix, and USB MIDI host](assets/breadboard-common-wiring.png)

| Build | Fit this hardware | Use it for |
| --- | --- | --- |
| **USB only** | Any supported RP2040 or RP235x board with MCU-native USB data | USB MIDI routing, transformation, preset selection and internal processing. Verify synth or DSP output with an in-memory test sink. |
| **USB and controls** | 3.3 V I²C OLED and two switches, or a 16-bit expander for twelve switches | Select patches and see status locally. |
| **USB and audio** | Stereo I²S DAC for playback or I²S codec for capture and playback | Play the internal synth through powered monitors or run a stereo effect. A future USB Audio device profile could also expose audio to the computer. |
| **Expanded bench build** | Any of microSD, an 8 × 8 RGB matrix, or a separately powered PIO USB host port | Load and save presets, display feedback, and connect a class-compliant USB MIDI controller alongside the computer. |
| **Stack protocol fixture** | I²C muxes and EEPROMs, or a second MCU and four wires | Test discovery, TDM framing and slot timing before bringing up the PCB stack. |

## Controller boards

Fit 2.54 mm headers if the board ships bare. Straddle the breadboard trench or use short female-to-male jumpers if the board covers the sockets. Wire by GPIO number or the marked XIAO header label.

| Board | Suggested setup | Board details |
| --- | --- | --- |
| **Waveshare RP2040-Zero** | First USB-only target and compact expanded bench build | USB-C. The common bench map uses edge GPIOs GP0–GP15. GP16 is the onboard RGB data line. The extra pads can be left alone. [Waveshare pinout and schematic](https://www.waveshare.com/wiki/RP2040-Zero) |
| **VCC-GND YD-RP2040** | Everyday breadboard with controls, audio, and storage | USB-C and two long header rows. Match `PICO_BOARD` to the fitted flash (`vcc-gnd_yd-rp2040_4m`, `_8m`, or `_16m`). Check power pins against your board revision. [YD V1.1 schematic](https://iot-kmutnb.github.io/blogs/rpi-rp2040/images/yd_2040_v1.1_schematic.pdf) · [Pico SDK YD board definitions](https://github.com/raspberrypi/pico-sdk/releases) |
| **Raspberry Pi Pico, Pico H, Pico W, Pico WH** | RP2040 alternative for the common bench map | Pico H and Pico WH have headers fitted. Use `pico` or `pico_w` as appropriate. Wi-Fi can stay off. [Raspberry Pi Pico series](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html) |
| **Raspberry Pi Pico 2 or Pico 2 W** | Reference RP2350A target and common bench map | Same MCU family as the custom PCBs. Use a headered version and select `pico2` or `pico2_w`. [Raspberry Pi Pico series](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html) |
| **Waveshare RP2350-Zero** | Compact RP2350A alternative using the common bench map | USB-C and GP0–GP15 on the edge. GP16 drives the onboard RGB LED. [Waveshare pinout and schematic](https://www.waveshare.com/wiki/RP2350-Zero) |
| **Waveshare RP2040-Plus or RP2350-Plus** | Common bench map with Pico-style headers and USB-C | Select the board definition for the exact flash size. Headered versions are available. [RP2040-Plus](https://www.waveshare.com/wiki/RP2040-Plus) · [RP2350-Plus](https://www.waveshare.com/product/raspberry-pi/rp2350-plus.htm) |
| **Seeed Studio XIAO RP2040, RP2040 Plus, or RP2350** | Compact USB and controls, audio, or storage using the XIAO map | Eleven GPIOs on the standard side headers. Use these first. The RP2040 Plus and RP2350 expose additional pads if a build needs more signals. D3 differs between RP2040 and RP2350. [XIAO RP2040 series](https://wiki.seeedstudio.com/XIAO-RP2040/) · [XIAO RP2350](https://wiki.seeedstudio.com/xiao_rp2350_arduino/) |
| **Waveshare RP2040-PiZero or RP2350-PiZero** | Optional kit for people who already have one and want onboard microSD and PIO USB | Use short jumpers or a 40-pin breakout on its Raspberry Pi-style connector. Give each board its own map for the onboard SD and PIO USB wiring. The RP2350 version uses RP2350B and lists a reserved PSRAM footprint. [RP2040-PiZero](https://www.waveshare.com/wiki/RP2040-PiZero) · [RP2350-PiZero](https://www.waveshare.com/wiki/RP2350-PiZero) |

**Using a different board?** Confirm that the connector routes USB data to the MCU, then select or write its Pico SDK board definition for flash and clocks. This also covers RP2354 boards with in-package flash. [Pico SDK board headers](https://github.com/raspberrypi/pico-sdk/tree/master/src/boards/include/boards) · [Raspberry Pi RP2354 announcement](https://www.raspberrypi.com/news/rp2350-a4-rp2354-and-a-new-hacking-challenge/)

## Wiring maps

### Common bench map

Use this map on the Zero, YD, Pico, and Waveshare Plus boards listed above. The native USB socket is the USB device in every profile and uses zero header GPIOs. The proposed assignments override SDK peripheral defaults when they differ.

| Add-on | MCU GPIOs | Breakout connections |
| --- | --- | --- |
| OLED, button expander, codec control, or discovery fixture | GP6 SDA, GP7 SCL (`i2c1`) | SDA to SDA and SCL to SCL. Use a 3.3 V bus. |
| SPI microSD | GP2 SCK, GP3 MOSI, GP4 MISO, GP5 CS (`spi0`) | CLK/SCK, CMD/DI, DAT0/DO, DAT3/CS respectively. Use GPIO-controlled CS. |
| I²S audio | GP10 BCLK, GP11 LRCLK, GP12 TX, GP13 RX | BCLK and LRCLK to the clock inputs. TX to DAC data in. RX from ADC data out when fitted. |
| WS2812 matrix | GP8 DATA | Through the 5 V logic buffer to panel DIN. |
| PIO USB host | GP14 D+, GP15 D− | Use the GridPico data pair and separate host-side power. [GridPico bench setup](https://github.com/NevynIt/gridpico/blob/main/api/pico-target.md) |
| First two buttons, or expander IRQ | GP0 and GP1 | Active-low switches to ground. GP0 can instead take the expander’s open-drain IRQ with a 3.3 V pull-up. Poll the expander initially. |

Reserve GP9 if an audio breakout requires a master clock and the audio driver supplies one. Use the adjacent GP10/GP11 pair for PIO clock generation. Set the bench profile explicitly so UART logging cannot claim button or host pins. The RP2040-Zero can use its onboard GP16 pixel for initial LED driver work.

### XIAO side-header map

![XIAO pin budget drawn as four groups. I²C uses D4 and D5. SPI uses D8, D10, D9 and D3. I²S playback uses D0 through D2. PIO USB uses D6 and D7](assets/breadboard-xiao-wiring.png)

| Add-on | XIAO labels | MCU GPIOs |
| --- | --- | --- |
| OLED, button expander, codec control, or discovery fixture | D4 SDA, D5 SCL | GP6, GP7 (`i2c1`) |
| SPI microSD | D8 SCK, D10 MOSI, D9 MISO, D3 CS | GP2, GP3, GP4, GP29 on RP2040/RP2040 Plus or GP5 on RP2350 for CS. Use GPIO-controlled CS. |
| I²S playback | D0 BCLK, D1 LRCLK, D2 TX | GP26, GP27, GP28 |
| Extra signals without PIO host | D6, D7 | GP0 and GP1. For example, assign one to ADC data from the codec and one to panel data or expander IRQ. |
| PIO USB host option | D6 D+, D7 D− | GP0, GP1. Allocate both pins to the host and use a polled button expander if controls are fitted. |

Use the common map or a XIAO expansion pad when you need more header signals. The XIAO RP2040 Plus and RP2350 expansion pads can require soldering. [XIAO RP2040 pin map](https://wiki.seeedstudio.com/XIAO-RP2040/#pin-map) · [XIAO RP2350 SDK pin map](https://github.com/raspberrypi/pico-sdk/blob/master/src/boards/include/boards/seeed_xiao_rp2350.h)

## Off-the-shelf add-ons

Tie signal grounds together. Power 3.3 V modules within the board regulator's current budget. Feed the matrix and USB host from a regulated 5 V supply path separate from the computer-facing USB VBUS.

| Function | Parts and first check |
| --- | --- |
| **OLED and buttons** | 3.3 V SSD1306 breakout (`0x3C` or `0x3D`) and two active-low switches. For twelve buttons, use a TCA9555 on a stock TSSOP-to-DIP adapter or a register-compatible breakout at `0x20`. [OLED hookup](https://learn.adafruit.com/monochrome-oled-breakouts/circuitpython-wiring) · [Project button map](../hardware/ui/button_map.csv) |
| **Stereo output** | Adafruit PCM5102. Wire BCLK, LRCLK/WSEL, and TX/DIN. Play a tone through each line output. [PCM5102 connections](https://learn.adafruit.com/adafruit-pcm510x-i2s-dac) |
| **Stereo input and output** | SparkFun WM8960. Use its I²C and I²S hookup and start with its documented loopback settings. This verifies the audio engine. The product's TLV320AIC3101 and TDM use their own driver. [WM8960 loopback](https://learn.sparkfun.com/tutorials/audio-codec-breakout---wm8960-hookup-guide/example-8-i2s-passthrough) · [Product audio BOM](../hardware/audio/bom.csv) |
| **microSD** | Adafruit #4682 or comparable 3.3 V SPI breakout. Test loading and saving a preset and booting with the card removed. [microSD breakout wiring](https://learn.adafruit.com/adafruit-microsd-spi-sdio/pinouts) |
| **RGB matrix** | One WS2812 pixel first, then an 8 × 8 panel, a 5 V `SN74AHCT125N` buffer and a dedicated power path sized for the panel. Check pixel order at low brightness. [TI buffer datasheet](https://www.ti.com/lit/ds/symlink/sn74ahct125.pdf) · [NeoPixel wiring and power](https://learn.adafruit.com/adafruit-neopixel-uberguide/best-practices) |
| **USB MIDI host** | USB-A receptacle breakout and a protected, current-limited 5 V supply. Start with a known class-compliant MIDI controller and check both USB roles together. [Pico-PIO-USB](https://github.com/sekigon-gonnoc/Pico-PIO-USB) · [GridPico bench setup](https://github.com/NevynIt/gridpico/blob/main/api/pico-target.md) |

<details>
<summary>Wiring details for power, pull-ups, and USB host</summary>

- Start I²C at 100 kHz. Account for breakout pull-ups and use the [project's active-low button scheme](../hardware/ui/button_map.csv). For inputs that rely on being pulled low on RP2350 A2, follow the GPIO erratum guidance. [TI TCA9555](https://www.ti.com/product/TCA9555) · [Raspberry Pi RP2350 errata update](https://www.raspberrypi.com/news/rp2350-a4-rp2354-and-a-new-hacking-challenge/)
- On the SN74AHCT125N DIP, connect MCU data to pin 2 and panel DIN to pin 3 through a series resistor. Ground pins 1 and 7, power pin 14 from 5 V, and add 100 nF across the buffer supply. Tie unused OE inputs high and unused data inputs low. Follow the panel's bulk capacitance and power wiring guidance. [TI buffer datasheet](https://www.ti.com/lit/ds/symlink/sn74ahct125.pdf) · [NeoPixel wiring and power](https://learn.adafruit.com/adafruit-neopixel-uberguide/best-practices)
- For PIO USB, use short matched data leads with 22 Ω series resistors near the MCU. Keep the pair off the breadboard rails. Start with the upstream example's 120 MHz system clock and reserve its three PIO state machines plus its DMA channel. Measure resource use again with audio and LEDs active. [Pico-PIO-USB](https://github.com/sekigon-gonnoc/Pico-PIO-USB) · [Upstream dual-role example](https://github.com/sekigon-gonnoc/Pico-PIO-USB/blob/main/examples/host_hid_to_device_cdc/host_hid_to_device_cdc.c)

</details>

## Product protocol fixtures

### Discovery across a gap

```mermaid
flowchart LR
    MCU["Controller · GP6 / GP7"] --> ROOT["Root mux · 0x72"]
    ROOT -->|Channel 0| BAY["Bay 1 · shared I²C branch"]
    BAY --> M0["Module mux · 0x70"]
    BAY -.-> GAP["Empty height · 0x71"]
    BAY --> M2["Module mux · 0x73"]
    M0 -->|Channel 0| E0["EEPROM A · 0x50"]
    M2 -->|Channel 0| E2["EEPROM B · 0x50"]
```

- Use three TCA9548A breakouts. Strap A1 high on the root and A0 and A1 high on the `0x73` module. Restrict channel writes to channels 0–3 to match the product's TCA9546A. [Mux breakout](https://learn.adafruit.com/adafruit-tca9548a-1-to-8-i2c-multiplexer-breakout?view=all)
- Give each module a 24LC02B-I/P EEPROM with a distinct descriptor. Connect pin 8 to 3.3 V, pin 4 to GND, pin 5 to SDA and pin 6 to SCL. Use WP low for programming and high for normal operation. Add pull-ups to 3.3 V on isolated segments as needed. [EEPROM datasheet](https://ww1.microchip.com/downloads/en/DeviceDoc/21709J.pdf)
- Confirm the scan finds `0x73` after the empty `0x71` and each mux isolates its own `0x50`. Move one module to root channel 1 and repeat. For the Compact Base path, use two independent I²C buses in place of the root mux. [Project discovery overview](../docs/product-guide/miniMIDI-v2.md#follow-the-i2c-tree)

### TDM and memory

| Fixture | Wire or fit | Test |
| --- | --- | --- |
| **Two-board TDM** | Common GND, controller GP10 → peer GP10 for BCLK, GP11 → GP11 for FS, and controller GP12 → peer GP13 for one data lane. | Start with one clock master and one data driver. Send a fixed slot pattern and verify frame timing and slot order. Use the PCB stack to verify shared drivers, codec arming, and signal integrity. [Project audio bus overview](../docs/product-guide/miniMIDI-v2.md#what-the-base-manages) |
| **Optional QMI PSRAM** | Factory-fitted PSRAM on a board such as the 8 MB Waveshare Core2350B. | Verify that board's chip select and timing. Keep base processing within internal SRAM and use the product board definition on Processing A3. [Waveshare Core2350B](https://www.waveshare.com/product/raspberry-pi/core2350b.htm) · [Processing A3](../hardware/processing/START_HERE.md) |

## Firmware development order

1. **Zero → YD → Pico 2.** Build a Pico SDK/TinyUSB UF2 per board. Flash with BOOTSEL, enumerate as USB MIDI, and pass a known processing check such as transposing a note-on and its matching note-off. Unplug and reconnect with zero add-ons. [TinyUSB MIDI reference](https://github.com/hathach/tinyusb/tree/master/examples/device/midi_test)
2. **Keep one application.** Share MIDI, presets, and DSP. Use board definitions for flash and clocks and profiles for fitted add-ons. Ship a built-in patch and internal audio test sink. Budget the baseline for RP2040's 264 KB of SRAM and the smallest supported flash. [Pico hardware specifications](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html)
3. **YD → Pico 2 → XIAO.** Add controls, SD, audio and pixels one at a time. Verify optional failures leave USB available. Add PIO USB host after the native USB and peripheral paths work. Check for audio underruns with both USB roles active.
4. **Fixtures → PCB stack.** Test discovery and TDM on the bench, then build the shared application with the Base and Processing [GPIO and stack maps](README.md).

Release USB-only UF2s first. Publish the larger profiles and list the add-ons verified with each board as they pass the bench checks.
