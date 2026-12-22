# Which 40-pin header?

**Linux Zero and Zero 2 W** can use stock seating with SPI0 and USB audio. **Leave the HAT off the RP2040-PiZero header** unless using the isolated interposer below. A grounded key on the stock header could pull down an actively driven microSD or USB net even when the display software is off. Headless is the default.

These are design and build checks. The adapters have not been electrically commissioned. Disconnect power before changing hardware. Confirm the exact board revision, header orientation, supply contacts and isolation by continuity before power. Keep signals at 3.3 V. No separate USB or 5 V feed from the adapter.

## Trace by physical contact

For the Waveshare **1.3 inch LCD HAT**, 240 × 240 ST7789 with three keys and five joystick contacts. Read the contact column on the **HAT** socket. The two middle columns show where direct seating lands. The last column is the proposed RP interposer output. E0–E7 are the expander's GPIOs. All switches close to ground.

| HAT signal | Contact | Linux BCM, both models | Direct RP GP (conflict audit only) | RP interposer destination |
|---|---:|---:|---|---|
| DIN / MOSI | 19 | 10 | 11 TDM | J4 19 · GP11 SPI1 TX |
| CLK | 23 | 11 | 10 TDM | J4 23 · GP10 SPI1 SCK |
| CS | 24 | 8 | 8 TDM | J4 24 · GP8 software CS |
| DC | 22 | 25 | 25 DVI | J4 21 · GP12 |
| RST | 13 | 27 | 27 DVI | J4 33 · GP13 |
| BL | 18 | 24 | 24 DVI | J4 7 · GP14 |
| Key 1 | 40 | 21 | 21 SD CS | E0 |
| Key 2 | 38 | 20 | 20 SD MISO | E1 |
| Key 3 | 36 | 16 | 16 DVI CEC | E2 |
| Up | 31 | 6 | 6 J2 D+ | E3 |
| Down | 35 | 19 | 19 SD MOSI | E4 |
| Left | 29 | 5 | 15 I²S | E5 |
| Right | 37 | 26 | 26 DVI | E6 |
| Press | 33 | 13 | 13 I²S | E7 |

### Linux Pi Zero and Pi Zero 2 W

- Use the keyed orientation with pin 1 at 3V3. Stock **LinuxStock** uses SPI0 CE0, mode 0. Enable SPI0 and give the service access to spidev0.0 and gpiochip0 with the BCM line layout. Only one owner. Retire the older R147 screen task before enabling this one. Reserve BCM 7–11, including the default MISO and second CS muxes. Avoid another SPI0 display or overlay. SPI1 also clashes with HAT keys on BCM 16, 19, 20 and 21.
- On both base device trees, SDHOST uses BCM 48–53. USB OTG has dedicated signals. No header collision with on-board SD or USB audio/MIDI. These checks do not determine USB role, current, storage throughput or CPU budget.
- PCM/I²S and PCM-based TDM use BCM 18–21. BCLK 18 is free. Frame sync 19, DIN 20 and DOUT 21 collide with Down and Keys 2 and 1. **LinuxPcm** requires a physical adapter isolating HAT 35, 38 and 40 from their Pi counterparts. Route HAT 35 → Pi 11 (BCM17), HAT 38 → Pi 15 (BCM22), HAT 40 → Pi 16 (BCM23). Leave other contacts straight. Pass `hat::pcm` as reserved when using PCM. This frees the pins only. Multi-lane TDM needs its own transport solution.

### Waveshare RP2040-PiZero

Use **RpExpander** only with an isolated breakout. Start with **no** through connections. Wire the six display signals in the table. Use J4 1/17 for the confirmed 3V3 HAT rail and J4 ground contacts 6, 9, 14, 20, 25, 30, 34, 39 to the matching HAT grounds. Leave VBUS 2/4 isolated and all unused signals open. Confirm HAT rail requirements for the actual module before assembly. Do not mount directly even for a headless test.

1. Add one MCP23008 (3.3 V, dedicated address 0x20). Tie VSS and A0–A2 to ground, VDD and active-low RESET high to 3V3, decouple locally with 100 nF. Leave INT open. Use GP4 / J4 8 for SDA and GP5 / J4 10 for SCL. Provide I²C pull-ups to 3V3 on this dedicated short 400 kHz bus, accounting for those already on a breakout. The chip's internal switch pull-ups are separate.
2. Connect eight isolated HAT switch contacts to E0–E7 per table. The driver programs all eight as inputs with pull-ups. It checks the pull-up register before enabling SPI1. No automatic I²C scan. Do not share this address or attach another device here.
3. SPI0 GP18–21 remains with the onboard microSD. J1 stays native USB. J2 GP6/7 remains available for the existing PIO USB role. GP0/1 and HDMI nets GP2/3/16/22–29 remain untouched. This driver reserves no PIO state machines, IRQ handlers or DMA channels.
4. **R146 bus roles and this interposer are mutually exclusive.** GP4/5 carry R146 control, GP8–11 TDM, GP12–15 local I²S. Pass `hat::bus | hat::i2c` to reject a HAT request during bus use. Remove the interposer with power off before using those bus roles. A software flag cannot electrically isolate it. For simultaneous bus audio, run headless on RP or put the HAT on Linux.

## Evidence and limits

The offline trace uses the [Waveshare HAT pinout](https://www.waveshare.com/wiki/1.3inch_LCD_HAT) as recorded in R147's retained `kit/screen.py` and setup guide, plus the [RP2040-PiZero schematic](https://files.waveshare.com/wiki/RP2040-PiZero/RP2040-PiZero-Schematic.pdf), sheet 1, SHA-256 `947453e07fea48d1c3eaa1f43f4533f2405214e7a34de302ed1ba32898627941`. J4's BCM legend and its RP net labels are separate tables in [pins.hpp](pins.hpp). Static assertions cross-check each signal and the reserved masks. R146 at `756919787076` supplies the firmware bus assignments.

[Offline audit](evidence/pins.txt) checks both Linux board device trees from the unmodified base image, SPI0, CS, I²S and SDHOST pin groups, and the original HAT key table. Rerun with `bash audit.sh` where the retained R147 build inputs exist. The package excludes the image and private configuration. No new vendor download or physical reading was made. Revision-specific supply wiring, panel rotation, colour order, backlight, input polarity, contact bounce, transfer timing, signal integrity and simultaneous SD/USB load still need hardware verification.
