# Home builds · 1 January 2027

[Browse all 50 builds](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html) and select any combination of filters. Select **Use in wizard** to take the chosen wiring and a starter rack into the two designers. Each number refers to one alternative assembly. Hardware YAML carries an editable design, a portable pin snapshot and the original parts and wiring notes. If you edit a pin in Hardware Designer the saved connections take precedence over those historical notes.

## Illustrated catalogue

[Download the offline collection](https://nevynit.github.io/miniMIDI-v2/configurator/hardware-design/miniMIDI-Breadboard.zip) for the gallery, diagrams, printable guides and editable projects. Extract the ZIP and open catalogue.html.

[Browse the catalogue](https://ai.dweomyr.it/minimidi/configurator/hardware-design/shop.html) or open [Zero line outputs with side headers](https://ai.dweomyr.it/minimidi/configurator/hardware-design/shop.html?f=sides&f=line). The board list accepts alternatives. Other filters must all match. Each count shows how many builds match that choice under the remaining constraints. Search, filters, mount and order are encoded in the URL. Module artwork is illustrative. Use the signal list and assembly SVG for connections.

[Open the music gallery](https://ai.dweomyr.it/minimidi/configurator/hardware-design/shop.html?art=music&view=gallery). **Artwork** switches all 50 projects between component illustrations and generated musical covers. **View** independently switches between detailed cards and a gallery. The default is Hardware with Cards. The browser remembers both choices when storage is available. Explicit URL choices take priority.

The [Pocket arpeggiator build sheet](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=07&pins=sides#detail) shows the cover and components together. Select either image to enlarge it. The price list uses individual component illustrations. Check the linked part and signal map for physical details. Gallery previews also show both images. Select the smaller image to swap them without changing the catalogue preference.

Select a gallery image to open its build. Previous and Next follow the filtered order. Left and right arrow keys step through the same list. Escape closes the preview. The ten orders include musical goal, preset instrument, board, feature count and unpriced extras. The instrument order puts builds without a preset instrument last. Prices follow the selected basis. Gallery pictures illustrate musical use. Check actual parts, driver support and wiring on the build page.

Deploy the six WebP sheets in `covers/` alongside the shop modules. Each sheet contains a three-by-three grid in build number order, left to right and then down. The last sheet supplies builds 46–50. The replay verifies unique cover positions, image decoding, filter preservation, gallery navigation, responsive widths and stable build identity across every ordering. The offline exporter copies these sheets alongside `catalogue.html`.

Price filtering and sorting use either the main processor board or the sum of linked items in [the estimate](../../configurator/web/hardware-design/build-cost.mjs). Prices are in USD. For instance, [02](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=02&pins=sides#detail) combines a [bare Zero](https://www.waveshare.com/rp2040-zero.htm) at $3.99 with an [example line converter](https://www.adafruit.com/product/3678) at $6.95. The $10.94 subtotal excludes headers, breadboard or perfboard, power, cables, playback equipment, passives, freight and tax. Switches use one full pack. A fitted card socket needs no additional reader. Each build lists extra unpriced equipment separately. The WeAct reference is historical, YD uses a wholesale range and the microphone uses a single seller listing. Check revision, minimum quantity and local availability. Prices and GPIO assignments describe separate aspects of the build.

All 50 builds have two mounting sheets. For a breadboard, A–E form one strip per numbered row. For perfboard, solder insulated links on isolated pads. An additional row starts from B on the preceding row when a net has more than four endpoints. Keep connector cables, seated HAT contacts and internal traces out of the patch field. For connector-only builds the base provides support and cable retention. These are top-view connection guides, with flying leads for boards that do not fit. Confirm contact spacing and continuity before applying power.

All 16 RP2040-Zero builds additionally support the embedded `bench_zero_sides` profile. The [Zero schematic](https://files.waveshare.com/upload/4/4c/RP2040_Zero.pdf) and [fixture coordinates](../environment/r9g/pins.csv) identify two nine-contact rows on 15.24 mm centres. With USB at the top, GP8 and GP14 remain available at the corners. The five central contacts GP9–GP13 can be absent or extend horizontally with no connection. Keep underside pads open. Verify physical clearance on the module. Never put a downward third row into shared strips.

| Signal | Standard | Side headers |
|---|---|---|
| Encoder A, B | GP8, GP9 | GP8, GP14, sampled separately |
| I²S BCLK, WS | GP10, GP11 | GP26, GP27 |
| DAC or amp data | GP12 | GP28 |
| Microphone data | GP13 | GP29 |
| PIO host on 26 | GP14, GP15 | GP14, GP15 with direct resistors and no encoder |

On 26, keep the Zero beside the breadboard to avoid loading the USB pair with terminal strips. No TDM roles change. Firmware must support the chosen routes. The reader and browser checks establish editable mappings only.

The catalogue replay validates 132 mounting sheets, checks all assigned side GPIOs in the portable files, opens the alternative 02 in Hardware Designer and saves all 16 alternate projects through the wizard. It also checks filter intersections, price basis, URL reload, mobile widths and SVG text bounds. Each `sides/` folder holds a complete alternative for that build, including the matching Firmware Designer project. `prices.csv` lists the reference lines. A subtotal repeats per line and should be counted once per build.

## Change the board

Use the **Board · parts subtotal** menu on a build sheet or in the gallery preview. It lists alternatives in ascending order of priced parts, including an external card reader where required. The catalogue grid and its filters describe the original builds. The menu changes only the open build. The cover and starter music stay the same. Check the revised power and wiring notes before reusing a harness. Costs exclude the listed extras. In particular, the YD quote uses a wholesale listing.

[07 on YD-RP2040](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=07&board=yd#detail) keeps the two keys on GP0 and GP1 and the encoder on GP8 and GP9. The RP2040-Zero side variant moves encoder B to GP14. [15 on RP2040-Zero](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=15&board=zero#detail) uses GP10–12 and a compatible 3.3 V DAC input. Its original WeAct build uses GP18, GP19, GP22 and external DAC power.

- The [common map](../../firmware/breadboard-builds.md#common-bench-map) covers YD, both Waveshare Zero MCUs, [Pico](https://datasheets.raspberrypi.com/pico/pico-datasheet.pdf) and [Pico 2](https://datasheets.raspberrypi.com/pico/pico-2-datasheet.pdf). Only the RP2040-Zero gets the special socket and side-header drawings. WeAct alternatives use the existing R9 peripheral map, which has no assigned button or encoder terminals.
- The PiZero MCUs use their own header contacts, USB pairs and onboard card routes. Linux builds can switch between Raspberry Pi Zero and Zero 2 W. Check CPU headroom on the selected platform. Linux retains separate rack and hardware files.
- 27–30 retain their TDM pair, 33–34 retain their host-only USB-C power and data arrangement, and 49–50 retain the RP2350-PiZero HAT map. These limits reflect the current profiles.

There are 236 board choices across 50 builds including the original board on each. 42 builds have alternatives. Including the separate side-header maps gives 270 wiring configurations. The 204 new export folders are under each build's `boards/` directory. The offline gallery opens the selected mounting sheet. Use `board-prices.csv` to find the matching exported project. Browser checks compare the complete hardware YAML and rack against the wizard exports. They do not measure throughput or prove driver operation on physical boards.

## Where to start

- [01 · Two-key remote](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=01) uses GP0 and GP1 on a loose Zero, with one active-low switch per input. The USB device uses no header pins. Keep the UART off those contacts.
- [02 · Pocket piano](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=02) uses GP10 BCLK, GP11 WSEL and GP12 DIN on the purple line module. The 3–5 V VIN variant can take local 3V3 after checking supply margin. Do not feed its 3Vo output. Connect to a line input. Check the [UDA1334A breakout reference](https://learn.adafruit.com/adafruit-i2s-stereo-decoder-uda1334a/pinouts) against the actual module.
- [19 · Buttons and piano](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=19) combines the two unchanged harnesses. The socket carrier is an isolated-pad perfboard with a 16 × 15 hole area. The outside hole centres span 38.10 × 35.56 mm. Dry fit the sockets and USB cable. The alternate breadboard drawing keeps all modules on flying leads so the short edge GPIOs stay independent. The two drawings are alternatives.
- [17 · USB studio](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=17) uses a separate WeAct host setup and the USB audio adapter. [27–30](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=27) use only the two-board A/C subset of the recorded TDM fixture. Start with one PC and two independent USB cables. Do not connect positive rails together.

## Five more boards · builds 31–50

[Show the 20 additions](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?collection=new) or filter by processor and parts. The first 30 numbers remain stable. Check cables, headers, media and any extra devices in the selected parts list. The original Linux Zero builds do not depend on Wi-Fi. Board estimates use the [January survey](../../docs/board-survey.md).

| Builds | Processor and starting point | Wiring evidence and boundaries |
|---|---|---|
| 31–34 | RP2350-USB-C, assumed SKU 34641. [33](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=33) uses APC and USB audio through a hub. | [Standalone reference](../apc-emulator/usb-host/README.md#waveshare-rp2350-usb-c) uses native host on port 6 and power on 9. The [schematic](https://github.com/waveshareteam/RP2350-USB-C/blob/main/hardware/schematics/RP2350-USB-C.pdf) shows the shared supply. Only 32 requests PIO host on GP12/13. Check the [vendor FAQ](https://docs.waveshare.com/RP2350-USB-C/FAQ) before assuming hot-plug support. |
| 35–38 | RP2040-PiZero. [37](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=37) pairs a card with the 1334 DAC. | [R146](../mmedia/r146/README.md#physical-assignments-and-limits) and the [schematic](https://files.waveshare.com/wiki/RP2040-PiZero/RP2040-PiZero-Schematic.pdf) establish J1 native, J2 GP6/7, SPI0 GP18–21, I²C GP4/5 and I²S GP12–15. The direct HAT connection would put switch contacts on active card and USB lines. |
| 39–42 | Raspberry Pi Zero. [41](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=41) takes USB MIDI from a computer and plays to a line input. | [Zero family](https://www.raspberrypi.com/documentation/computers/zero.html) and [header audit](../probe-hub/r162/WIRING.md). Use one OTG role at a time. Header I²S needs BCM18/19/21 for playback. Linux boot storage uses the board SDHOST pins. |
| 43–46 | Raspberry Pi Zero 2 W. [46](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=46) adds an LCD HAT to the APC and USB audio configuration. | [Linux player](../apc-emulator/r186/README.md). The stock panel occupies BCM19/20/21, so both Linux HAT builds use USB audio. Hardware YAML and the musical rack travel separately on Linux. No Pi firmware or OS image is generated. |
| 47–50 | RP2350-PiZero. Start with [49](https://ai.dweomyr.it/minimidi/configurator/hardware-design/bench.html?build=49) and the computer as sound source. | The [schematic](https://files.waveshare.com/wiki/RP2350-PiZero/RP2350-PiZero.pdf) separates J2 GP28/29 and SDIO GP30/31/40–43 from the [LCD HAT](https://files.waveshare.com/upload/a/a6/1.3inch-LCD-HAT-Schematic.pdf) contacts on J5. The GP12–14 playback proposal in 48 reuses the RP2040 pin convention on a separate board. Build 50 needs real simultaneous MIDI, USB audio and storage tests. |

The [additional profile generator](../../configurator/web/hardware-design/bench-zeroes.mjs) reuses the guide panel profiles and standard USB components. Onboard traces and HAT contacts are shown for inspection. Duplicate jumpers would be incorrect. GP refers to the microcontroller GPIO, BCM to Linux device-tree numbering, and P, J4 or J5 to physical contacts. A matching pin map does not prove a running driver.

## Evidence and limits

The primary baseline was caaf72a9 and the wizard baseline was 3e7413ca. Prototype close-ups established module families and header orientation. A visible label alone cannot establish silicon, contact clearance or continuity. The public illustrations use original vector artwork.

| Evidence | Decision |
|---|---|
| [Earlier close-up notes](../probe-hub/docs/bench-build.md#what-the-close-ups-show) | Confirm contact groups on encoders and buttons. Use assembled audio modules for these designs. |
| [Common pins](../../firmware/breadboard-builds.md#L42-L51), [R9g contact list](../environment/r9g/pins.csv) and [Zero orientation](../probe-hub/r74/README.md#one-connector-convention) | On a loose Zero or YD use the common map. GP8/9 as encoder phases are a proposed use when the strip, MCLK and TDM are absent. Carrier coordinates translate the recorded Zero grid, columns 29–35 and rows 1–9, to E2–K10. [Zero schematic](https://files.waveshare.com/upload/4/4c/RP2040_Zero.pdf) |
| [R95](../probe-hub/r95/README.md) and [R131](../probe-hub/r131/README.md) | OLED acknowledged 0x3C and showed a visible change. Controller unknown. GP19 stayed high and the SD card never entered idle. Keep the fitted audio and SPI wiring inactive and isolate the warm Mic 1. Stereo capture requires two known-good microphones. The [INMP441 example](https://invensense.tdk.com/wp-content/uploads/2015/02/INMP441.pdf#page=11) and [MAX98357A reference](https://learn.adafruit.com/adafruit-max98357-i2s-class-d-mono-amp/pinouts) describe the assumed modules. Confirm speaker ratings. |
| [R9g leads 106–110](../environment/r9g/wires.csv), [installed map](../environment/BENCH.md#board-and-peripheral-map) and [USB replay](../usb-descriptors/r112/README.md) | GP22 is the optional line route on a fresh WeAct build. On the existing panel it stays open. USB audio had a separate streaming trial. Confirm protected host power on any new socket. |
| [Wired R9](../../configurator/web/designs/wired-r9.yaml), [R280](../audio-buffers/r280/README.md) and [R278](../audio-buffers/r278/README.md) | A drives GP8/9 and GP4. C follows and returns on GP5. No second clock master, Zero transmitter, implicit lane lease, discovery wiring, slot count or bridge allocation. The physical digital trials do not cover the new musical combinations. |

The browser exercises a musical sketch with generated MIDI events. Microphone profiles consume the I²S clock pair and expose a separate SD input. Two microphones share one logical receiver. Switch and encoder assignments describe intended controls. No host firmware, microphone stream, distributed deployment or real-time performance is implied. USB host and the two-CPU configurations need additional integration. No physical operations took place.

## Reproduce the handoff

Deploy the Hardware Designer model, matching Firmware Designer hardware reader and complete guide directory together. See the [reader rebuild](README.md#build-and-replay). The first four profile IDs select RP2040 or RP2350B resources. Eight additional IDs cover the new processors and their panel variants. No boot image is selected. Run from the repository root with Node 22 and Playwright installed. Use the existing authenticated services or the lab interfaces.

```sh
export DESIGNER_ORIGIN=http://127.0.0.1:8115
node labs/hardware-design/bench-check.mjs
export BENCH_OUT="$(mktemp -d)"
node labs/hardware-design/bench-browser.cjs
node labs/hardware-design/bench-check.mjs
node labs/hardware-design/shop-check.mjs
node labs/hardware-design/board-options-check.mjs
node labs/hardware-design/board-options-browser.cjs
# With esbuild on PATH, include the interactive offline catalogue.
python3 labs/hardware-design/shop-export.py
(cd "$BENCH_OUT" && zip -qr ../miniMIDI-Breadboard.zip .)
```

The original 30 distinct signal maps passed both readers and the hardware editor round trip. The browser test checked filters and widths 320, 390, 768 and 1280, opened 02 in Hardware Designer and saved all 30 projects through the wizard. It also reopened and saved 30 in Firmware Designer with both processors intact. WebAssembly ran 750 blocks per example. 01 returned C3 and G3, 02 peaked at 32.5% and 30 peaked at 16.5%. The offline check compares embedded hardware and rack data with both separate YAML files and rejects a stale pin assignment. It produces the illustrated index, 30-page PDF and three carrier sheets. The existing guide and wizard replays, 895 model cases and Pico/Compute transfers passed. The configurator suite passed 73 tests with the private fixture skipped.

The affected surfaces are the guide, Hardware Designer, wizard and Firmware Designer reader. Repeat the same cases if any shared profile, GPIO rule or module key changes. No change to the nine target builds, bench assignments or round state.


### Expansion replay from 3a985e30

The updated replay checks 50 distinct assemblies and validates native USB exclusivity, PIO D+/D− pin pairs, card contacts, panel conflicts and the two different CPU families in the existing R9 pair. The browser test exports 50 hardware designs, 50 racks and 42 RP firmware projects. It checks the Linux boundary and reopens the Linux rack without attaching a different processor. The printable set contains a 50-page catalogue, a 20-page supplement and the original three carrier layouts. Check the original pin maps separately from the optional side-header routes.

The new sample runs each exercised 750 local blocks. Builds 33 and 37 peaked at 32.5%, 41 at 16.5%, 46 at 22.5% and 50 at 33.6%. Build 49 produced C3 and G3 in the first MIDI block. These results are from WebAssembly, with a Pico 2 budget for Linux. No USB audio transfers, real-time guarantees or physical HAT operation follow from these runs. Use the same on-device replay for RP2040-PiZero, Linux Zero and Linux Zero 2 W when those target owners next check the shared experience. No firmware was installed.
