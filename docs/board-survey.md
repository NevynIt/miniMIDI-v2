# Which boards are promising for miniMIDI?

**1 January 2027 · Manufacturer documentation and price snapshot.** Start with the [design principles](design-principles.md). Select the first musical task, count the required independent USB sessions and then compare complete builds. These are engineering candidates. No new board was programmed, connected or ordered. Links identify the primary evidence for ports and list prices. USD single-unit observations exclude tax, freight, tools, adapters, storage media, power, enclosure and any controllers or audio devices already owned. Recheck variant, stock and price before committing.

## Shortlist by musical result

| First result | Candidate and parts subtotal | What the player still needs | First decision |
|---|---|---|---|
| Play and edit a pattern without a computer | Waveshare RP2350-PiZero + 1.3-inch LCD HAT **$23.98** | Card, host cable arrangement, controller, power and a sound destination | First home kit. Demonstrate MIDI before adding local synthesis. |
| Play an APC through headphones | Adafruit Fruit Jam **$39.95** | Controller, headphones, power, optional card | First integrated sound candidate if available. Compare against a PiZero with hub and USB DAC. |
| Route USB MIDI with no PCB design | Waveshare RP2350-USB-A **$4.99** or Adafruit Feather USB Host **$17.50** | Power, cables and a compatible hub for two peripherals | Waveshare for a maker who accepts rework. Feather for the simpler physical setup. |
| Prototype a polyphonic touch strip | XIAO RP2350 + Trill Bar **$23.90** or QT Py RP2040 + Bar **$28.95** | I²C wiring or matching plug-to-plug cable, USB cable, host | Test the gesture before laying out electrodes. |
| Route between two computers | Two XIAO RP2350 boards **$9.80** for MCUs only | Inter-board link, power-domain design, two cables and firmware | Investigate as a new build. No ready-made two-computer bridge established here. |
| More samples and effects | Pi Zero 2 W + LCD HAT **$28.99** before headers | Pre-fitted header variant or assembly, OS card, hub, audio and power | Compare a common performance with the MCU build. |

The $15.97 gap between Fruit Jam and the MCU kit buys different things. The MCU kit includes a local screen and controls. Fruit Jam includes hub, RAM and audio. If the player already has a phone for display, compare the cost of adding a hub and DAC to the bare $9.99 board against $29.96. If the player already owns a MIDI sound module, a DAC may be unnecessary.

## Waveshare and Raspberry Pi

- **[RP2350-PiZero](https://www.waveshare.com/rp2350-pizero.htm) $9.99 + [LCD HAT](https://www.waveshare.com/1.3inch-lcd-hat.htm) $13.99.** The [pack photo](https://www.waveshare.com/img/devkit/RP2350-PiZero/RP2350-PiZero-details-pack.jpg) shows a fitted header. Confirm the shipped revision. The [J5 pin comparison](design-principles.md#why-the-rp2350-pizero-is-promising) finds no overlap with the card or PIO USB. The [schematic](https://files.waveshare.com/wiki/RP2350-PiZero/RP2350-PiZero.pdf) shows J2 GPIO28/29, R22/R23 marked NC, CC pull-downs and VBUS common with J4. Verify Type-C role signalling, cable and current path independently of software roles. A no-solder local UI is plausible. Full simultaneous host/device use remains an experiment. Leave optional PSRAM and DVI out initially.
- **[RP2350-USB-A](https://www.waveshare.com/product/rp2350-usb-a.htm) $4.99.** Native USB-C and a real Type-A receptacle on PIO. The [vendor FAQ](https://www.waveshare.com/wiki/RP2350-USB-A#FAQ) calls for R13 removal for host hot-plug and describes loss of PIO device use. The [drawing](https://files.waveshare.com/wiki/RP2350-USB-A/RP2350-USB-A.pdf) shows GPIO12 D+, GPIO13 D− and J1 VBUS on VSYS. Treat this as a dedicated host variant after verifying the fitted revision. Check the actual bias network. Do not copy resistor names across boards.
- **[RP2350-USB-C 34641](https://www.waveshare.com/rp2350-usb-c.htm?sku=34641) $5.49.** Retain as a software reference. The [FAQ](https://docs.waveshare.com/RP2350-USB-C/FAQ) also calls for removing the PIO D+ pull-up for hot-plug. Compare the [actual drawing](https://github.com/waveshareteam/RP2350-USB-C/blob/main/hardware/schematics/RP2350-USB-C.pdf) with the board. The prior APC experiment used the native host and a separate power input. That does not validate PIO host or simultaneous USB MIDI device service.
- **[RP2350-GEEK](https://www.waveshare.com/rp2350-geek.htm) $9.99.** Enclosed Type-A stick with a 1.14-inch display and TF slot. Consider a USB MIDI activity monitor, event logger or preset indicator attached to a host. It sees only events routed to it. No independent downstream host assumed.
- **[RP2350-Touch-LCD-1.28](https://www.waveshare.com/rp2350-touch-lcd-1.28.htm) $18.99–23.99.** Round touch panel and six-axis sensor. Test a virtual encoder with centre tap to change pages and tilt for modulation. Compare tactile control without looking at the screen. Check case variant and USB access.
- **[ESP32-P4-NANO](https://docs.waveshare.com/ESP32-P4-NANO).** Type-A OTG, Ethernet, TF, microphone and speaker interface suggest a networked sequencer. USB-C goes through a UART bridge. It cannot provide a general USB MIDI device on that jack by changing application firmware alone. Defer the ESP port unless networking is the goal.
- **[Pi Zero 2 W](https://www.raspberrypi.com/products/raspberry-pi-zero-2-w/) $15 base reference.** Prefer [factory headers](https://www.raspberrypi.com/documentation/computers/zero.html) for the HAT and reprice accordingly. Reuse the [Linux player](../labs/apc-emulator/r186/README.md). One OTG data path means a hub can add peripherals while the computer connection needs a separate interface or network display. Keep the original single-core Zero for people who have one.

## Other ready-made boards

| Board and evidence | Musical opportunity | What could change the decision |
|---|---|---|
| [Adafruit Fruit Jam 6200](https://www.adafruit.com/product/6200) $39.95, listed out of stock | RP2350, 16 MB flash, 8 MB PSRAM, microSD, USB-C client, two USB-A sockets, stereo headphones and mono speaker output. Test APC plus Launchpad with local synthesis. | [Pinout](https://learn.adafruit.com/adafruit-fruit-jam/pinout) shows one CH334F hub behind one PIO pair. Budget the shared bus, core, SD, I²S and power together. The DAC provides playback. Recording an external line source needs additional input hardware. |
| [Adafruit Feather RP2040 USB Host 5723](https://www.adafruit.com/product/5723) $17.50 | USB-C upstream, USB-A downstream and switchable 5 V boost. A useful bridge reference without connector assembly. | Adafruit budgets a second core and one PIO block for the documented implementation. Prove MIDI hub and feedback traffic first. |
| [PJRC Teensy 4.1](https://www.pjrc.com/store/teensy41.html) | Independent hardware USB host and device, microSD, [USB MIDI](https://www.pjrc.com/teensy/td_midi.html). Useful timing comparison when PIO is the limiting factor. | Requires the host header and cable. Account for a new build and programming path. The second controller is a host in this arrangement. |
| [M5Stack Tab5 K145](https://shop.m5stack.com/products/m5stack-tab5-iot-development-kit-esp32-p4) $60 listing, shown out of stock | [Hardware guide](https://docs.m5stack.com/en/core/Tab5) lists a 5-inch touch screen, SD, headphone output, speaker, USB-A host and USB-C device. Explore a self-contained performance console. | Check battery option, controller routing, independent class support, simultaneous MIDI, audio latency and browser deployment. A charging or flashing demo is insufficient. |

## XIAO for DIY USB MIDI

**Pick the RP2350 for a wired controller. None of these combinations provides an independent USB host and USB MIDI device out of the box.** A controller sends notes or CCs to a computer over one cable. A router must also power and enumerate a USB instrument while remaining visible to the computer.

Seeed single-unit USD prices observed during research, before shipping, taxes, headers, controls and cables. Links in the tables go to the manufacturer listings. This is a documentation review, without bench testing.

### Controller boards

Each has one USB-C receptacle. Use a data cable and firmware that enumerates as a class-compliant USB MIDI device. A serial connection alone won't do that.

| XIAO | USD | Why choose it | Independent router limitation |
|---|---:|---|---|
| [RP2350](https://www.seeedstudio.com/Seeed-XIAO-RP2350-p-5944.html) | $4.90 | Low cost for switches, pots and encoders. Seeed shows [USB-C and Grove wiring](https://wiki.seeedstudio.com/XIAO_RP2350_Pin_Multiplexing/). | [Raspberry Pi’s USB controller](https://pip-assets.raspberrypi.com/categories/1214-rp2350/documents/RP-008373-DS-4-rp2350-datasheet.pdf#page=17) supports host or device on one data pair. Switching roles drops the other connection. |
| [ESP32-S3, base](https://www.seeedstudio.com/XIAO-ESP32S3-p-5627.html) | $7.49 | Choose for Wi-Fi or BLE alongside wired MIDI. Wireless MIDI needs its own software. | [Espressif documents a shared USB PHY](https://docs.espressif.com/projects/esp-usb/en/latest/esp32s3/usb_host.html). Only OTG is general purpose. Serial/JTAG cannot act as a second MIDI device even with an external PHY. |
| [nRF52840 Sense](https://www.seeedstudio.com/Seeed-XIAO-BLE-Sense-nRF52840-p-5253.html) | $15.90 | BLE and onboard six-axis IMU suit tilt-to-CC. Also includes a digital microphone. [Seeed schematic](https://files.seeedstudio.com/wiki/XIAO-BLE/Res/260828_XIAO_nRF52840.pdf#page=3). | [Nordic USBD](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/usbd.html) is full-speed device only. No native USB host. |

### Expansion and display options

| Add-on | USD | Physical interfaces and practical use |
|---|---:|---|
| [XIAO Expansion Board](https://www.seeedstudio.com/Seeeduino-XIAO-Expansion-board-p-4746.html) | $14.90 | 0.96-inch OLED for preset names, one user button plus reset, Grove sockets (2 I²C, 1 UART, 1 A0/D0), servo header, microSD and 2 mm JST battery socket. Only one direct analog Grove input. Budget a multiplexer or external ADC for a bank of knobs. |
| [Round Display](https://www.seeedstudio.com/1-28-Round-Touch-Display-for-Seeed-Studio-XIAO-ESP32.html) | $18.00 | [1.28-inch 240×240 capacitive touch](https://wiki.seeedstudio.com/get_start_round_display/) for virtual pads or menus, microSD and 1.25 mm JST battery socket. Check pin sharing and graphics library support before adding controls. The battery plug differs from the OLED base. |

Check fitted headers and clearance. Neither expansion adds USB host. Budget for soldering if headers are loose.

**Prototype totals** with RP2350 are $19.80 for the OLED base or $22.90 for touch. These are controller subtotals.

## Build the expressive controller before the full keyboard

[Bela Trill Bar](https://shop.bela.io/collections/trill/products/trill-bar) costs $19 and measures 101.6 × 21.5 mm. It reports up to five touches on one axis with a size estimate for each. Use position for pitch and size for timbre. Size is a contact proxy. Avoid promising calibrated pressure or five persistent finger identities. Test adjacent touches, crossings, lifts, glissandi and held notes before mapping to per-note MIDI channels.

An [Adafruit QT Py RP2040](https://www.adafruit.com/product/4900) at $9.95 offers a convenient STEMMA QT connector. Budget a compatible Qwiic cable with plugs at both ends. The supplied Bar cable ends in pins. The XIAO route saves $5.05 if manual wiring is acceptable. [Trill Flex](https://shop.bela.io/products/trill-flex) at $19 allows a replaceable custom sensor, worth trying after the short rigid version. For twelve discrete pads, [MPR121 breakout](https://www.adafruit.com/product/1982) at $7.95 plus a $4.90 XIAO starts at $12.85 before electrodes and wiring. It requires separate work to estimate continuous position.

## What to prove before choosing a family

1. **Bridge** — compare the existing 34641 profile, a dedicated Type-A build and the Feather. Use a known USB MIDI keyboard and sound destination through a hub. Verify cold boot, LED return, sustain, disconnect, reconnection, routing persistence and event latency under traffic. Repeat with an upstream computer and independently sustained power.
2. **Home kit** — use the same song, APC mapping and 48 kHz workload on PiZero, Fruit Jam and Linux. Record total accessories, setup steps, startup, current, missed audio blocks, touch-to-sound delay and voice count during SD reads and screen refresh. Separate externally rendered MIDI from local audio.
3. **Duo** — prototype one native USB MIDI device per computer, passing framed events over an internal serial link. Keep power feeds independent and verify unpowered pin behaviour. Size the link for bursts and SysEx. Test simultaneous traffic and restart either computer. A hub cannot provide a second upstream session.
4. **Common software** — run the same actions in the browser simulator and on the target, compile and reinstall after initial provisioning, interrupt an update and recover. Attach and remove a display mid-performance. Check continuity as specified in the [design principles](design-principles.md#designer-runtime-and-display). Neither USB serial nor a boot drive alone establishes browser installation.
