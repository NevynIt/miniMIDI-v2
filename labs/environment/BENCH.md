# Shared miniMIDI bench

**21 December 2026 · Rebuild in progress.** Jill released the three-YD rig for teardown and is assembling the Wired R9 panel. No hardware is available to agents during the rebuild. R85 recorded the last silent handback at 01:19:46 UTC with SWD deselected and all UART bridges off. The old port, slot, power and wiring records below are historical.

When Jill makes hardware available, identify the actual probe, targets, connections and power sources before operating them. The four-port Zero still needs physical qualification in R49. R50 remains on hold for the WeAct USB checks. [R52](../orchestration/rounds/PLAN.md#r52--probe-hub--l--commission-the-breadboard-rig-peripherals-and-four-probe-ports) follows both results and Jill’s confirmation of the new wiring. Jill has mounted the components on the R9 print. The new wiring is proposed and has not been commissioned.

<a id="wired-r9d-proposal-for-the-rebuild"></a>

<a id="wired-r9e-proposal-for-the-rebuild"></a>

<a id="wired-r9f-proposal-for-the-rebuild"></a>

## Wired R9g proposal for the rebuild

Keep the glued panel intact. Follow the [wiring order](r9g/order.csv), [jumper quantities](r9g/picks.csv), [pin functions](r9g/pins.csv) and [lead IDs](r9g/wires.csv). The [white SYB-46](r9g/holes.csv) handles shared signals, most of A and the D UART pair. The [red and blue minis](r9g/probe-minis.csv) handle the two YDs. The [green mini](r9g/mini.csv) stays on top for the DAC. These tables describe a proposed harness. Verify it against the installed boards before using it.

**The B and C labels have exchanged places since R9e.** In Jill’s underside photo the SD opening and A’s native USB are at the top and the probe is at the bottom. The YD on the right beside blue is B on P1. The left YD beside red is C on P4. These are position names for this drawing. Check the actual board identities and port assignments in R49 and R52. Do not infer firmware, USB identity or device availability from the map.

**Follow the [endpoints](r9g/endpoints.csv) and [shared strips](r9g/shared-strips.csv).** For a connection marked “Two pins” in the guide, a direct jumper or any spare isolated strip for that pair works. Colours, lengths and intermediate holes are suggestions. Keep distinct signals isolated. On white, the four boards share GP2 on U01, GP3 on U03, GP8 on U05, GP9 on U09 and GP4/5/6 on U11/U13/U15 respectively. The OLED is a separate pair on A GP36/37. Keep GP7, GP26 and GP28 on the targets open.

**LED data on A.** Jill confirmed 3.3 V data for this strip. Lead 093 runs from A GP14 (H1.20) through the series resistor near DIN to the white strip input. Use 095 for the protected 5 V feed and 096 for its rated return. Leave the old R9f driver connections 094, 101 and 102 out. Check 093 again when carrying progress forward. The strip takes no signals from C.

### Probe first

With all power and USB cables removed, check [which five holes are connected](https://learn.sparkfun.com/tutorials/how-to-use-a-breadboard/all) and verify isolation between strips. Ignore both outer rails. In the photo the panel grid counts columns from the left and rows from the probe edge. Keep the original SYB numbering, counting columns from the right and holes from the bottom in each bank. L is above the gap and U below. The upper left contact is L23.5. On red count columns from the left and holes down from the white board. On blue count rows from the top and holes left from the outer right. Keep each pair on one side of the centre gap.

Fit 001 from probe ground to U23.1. Use U23.2 for B, .3 for A, .4 for the ground bridge to L14.3 and .5 for C. Leave all debug 3V3 pins open. Orange is SWCLK and yellow SWDIO. The proposed strips follow the visible leads. Check the actual strip where plugs obscure the contacts. Each pair of female–male jumpers meets on a single strip.

| Probe | Target | Orange SWCLK | Yellow SWDIO | Green TX → target RX | Blue RX ← target TX |
|---|---|---|---|---|---|
| P1 | Blue B | GP2 via B02 | GP3 via B01 | GP0 via B05 to GP1 | GP1 via B06 from GP0 |
| P2 | White A | GP6 via L22 | GP7 via L23 | GP4 via L09 to GP33 | GP5 via L10 from GP32 |
| P3 | D | Leave probe GP11 open | Leave probe GP12 open | GP9 via L15 to GP1 | GP10 via L17 from GP0 |
| P4 | Red C | GP28 via R02 | GP29 via R01 | GP26 via R05 to GP1 | GP27 via R06 from GP0 |

The red mini needs to leave the short edge of the probe accessible for GP9 and GP10. Orange also marks I²C SCL, SPI clock and I²S and TDM bit clocks. I²S word select is white and TDM frame sync is blue. Check pin labels on the orange 3V3 and USB D− leads. The length estimates use the nominal 210 mm panel, the photographed placements and bend allowance. Check the actual paths before tying wires. The two 20 cm female–female leads are for USB data.

**D ground.** The 0 V bar in the guide represents separate terminals with a shared return. Run 010 directly from D GND to its own rated return and 008 from the reference terminal to L14.2. For USB setup without a bar, use one temporary black 20 cm female–male jumper from D GND to L14.1 in place of 010. Keep 009 disconnected. Before fitting the external pair, power down, remove D’s USB and that temporary jumper, and verify 008 and 010. The [Zero power notes](https://www.waveshare.com/wiki/RP2040-Zero) describe the direct USB supply connection. Use a protected distribution block for load feeds and returns. R9f retires splice leads 006, 007 and 122. The numbered second halves of split jumpers are 124–149.

### What stays connected

A is the main instrument. Native USB alone is enough for the standalone design. Jill plans to fit all peripherals from the start. The [wiring checklist by configuration](r9g/configurations.csv) groups the wire numbers by what is fitted to the panel. Positions below are from the top with the SD opening toward you.

| Fit | Board and function | Wiring |
|---|---|---|
| Standard panel | A · front centre WeAct RP2350B. Synth, effects, sequencer, routing, storage and local controls | SD GP10–13, OLED GP36/37, strip DIN from GP14, mic 1 GP21 and amp GP20 with common GP18/19 clocks. The separate rear inlet supplies the protected load branches. |
| Common to any stack | A and each participating peer | Common ground, GP2/3 I²C, GP8/9 TDM clocks from A and GP4/5/6 data. Each peer has a removable branch to the same white SYB-46. |
| Second computer | C · rear left YD beside red | Its own computer USB cable supplies power and data. C has no 5 V jumper. Mic 2 uses C’s GP18/19 and GP21. |
| Hub test | B · rear right YD beside blue | Its USB connection to the red hub supplies power and data after the hub checks. A hosts the hub. Keep 091–092 open pending R50. |
| Extra compute | D · front left Zero | UART and ground for service. Use setup USB with 009 off or the separate 009–010 pair after power checks. |
| Bench service | Rear centre Zero probe | P2 A, P1 B, P4 C, P3 D (UART and reference only). Use only the ports for connected targets. Verify in R49. |
| Fitted option | Stereo line out on A | Include 106–110 on the full panel. Keep the speaker independent. The DAC remains optional for software. |

For a fixed multi-board bench, keep the links for all powered participants and choose roles in software. Isolate signal branches to unpowered boards. In the initial separate-lane layout A writes GP4, C writes GP5 and B writes GP6. D can receive. Its audio return needs a separately verified assignment before transmission. GP7, GP26 and GP28 remain reserved. The physical checks for R52 still cover all four targets.

### Red hub on A’s right-hand USB-C socket

Jill reports that the red bus-powered hub worked on USB-C without added CC connections. Use this specific plug as a fixed connection. The old black hub and the self-powered hub on the old C were separate devices. Leave the USB-A option unused. Retain the lead with slack, label the socket **RED HUB ONLY** and power down before changing cables. A normal [USB-C source uses CC and controls VBUS on attachment](https://www.ti.com/document-viewer/lit/html/SSZT748/GUID-8EF72458-ECA3-4FF5-86B1-AFA60AEFF352). This fixture is specific to the tested pairing.

In the new underside photo the socket is at right. Read the pads from bottom to top. Check the actual labels.

| Pad | Lead | Other end |
|---|---|---|
| G | 123 black | HUB return on the 0 V bar, directly. Use black 090 between A H1.3 and its own adjacent reference terminal on that bar. |
| D+ | 088 yellow | A GP16 H1.22 |
| D− | 089 orange | A GP17 H1.23 |
| V | 121 red | Dedicated switched, current-limited, reverse-blocking 5 V output from the protected distribution block |

Lead 121 is isolated until the switched output is available and checked. [Example switch function](https://www.ti.com/product/TPS2553). A passive splitter alone lacks that protection. Keep A’s native VBUS, all other USB sources and the bench 5 V separate. Start the fixed branch with A ready and turn it off before removing A power. Keep signals off unpowered boards, including B. No PC or charger on this right-hand port.

For the full harness, identify 118 panel leads, 11 for connection or verification after checks and 14 to leave open (057–060, 091–092 and 111–118). The full view selects D’s external supply with its setup USB removed. R50 still needs power, load, recovery and enumeration checks. Check the red hub empty, then with one suitable load. The [old APC descriptor](../probe-hub/docs/quiet-bench-results.md#usb-surfaces-and-host-drivers) declared a 500 mA maximum. Actual draw was not measured. A conventional [USB 2.0 bus-powered hub](https://www.alsa-project.org/files/pub/datasheets/usb/usb_20.pdf#page=199) budgets 100 mA per downstream port. Check the actual per-port and aggregate ratings. Use a separate rated path when needed for APC testing.

### Fitted DAC and rear supply inlet

View the top with the SD opening and A’s native USB facing you. Jill has already glued the rear inlet and the green mini breadboard. Leave both in place.

- **Optional line out.** The 17-row mini sits above the amp with its gap running front to back. Keep the jack pointing rearward. Its cable exits between the probe and the power inlet. Thread leads 106–110 individually through the mesh immediately left of the amp at about X133 Y132 from the rear left on top (X133 Y78 in the underside photo, measured from its upper left). Check the opening is free underneath. Check clearance near the white SYB-46.
- **External supply.** The second green USB-C breakout sits between the probe and B and faces the rear. It takes the white supply cable. Check the actual markings and polarity. Expected left to right on top is G, D+, D−, V. The new underside photo keeps this left-to-right order. Support the connector and strain-relieve the cable.
- **One supply port.** Use only a verified regulated 5 V power-only port. Check its current rating, total load and protection first. Use 119 black G and 120 red V for the rated, insulated distribution block. Insulate both data pins individually. The separate right socket uses only the protected hub output described above. Never feed the hub brick voltage into the panel or parallel USB supplies. Leave the strip, amp and D supply off until the load budget is verified. D may only use its external feed when USB is disconnected.

### A local audio

Use the [WeAct pinout](https://github.com/WeActStudio/WeActStudio.RP2350BCoreBoard/blob/main/HDK/RP2350B_PINOUT.png) and [schematic](https://github.com/WeActStudio/WeActStudio.RP2350BCoreBoard/blob/main/HDK/RP2350B_SCH.pdf). A supplies the local I²S clocks. The shared TDM bus has its own GP8 and GP9 clocks.

| A header | Function | Destination |
|---|---|---|
| GP18 · H1.24 | I²S BCLK out | L02.1 feeds Mic 1 SCK on .2, amp BCLK on .3 and DAC BCLK on .4 |
| GP19 · H1.25 | I²S word select out | L04.1 feeds Mic 1 WS on .2, amp LRC on .3 and DAC WSEL on .4 |
| GP20 · H1.26 | Speaker data out | MAX98357A DIN via L07 |
| GP21 · H1.27 | Mic 1 data in | Mic 1 SD via L13 |
| GP22 · H1.28 | Stereo line data out | WCMCU-1334 DIN only, independent of the speaker |

For the optional A and DAC trial alone use leads **002, 003, 008, 079, 081 and 106–110** plus **119–120** for the separate supply inlet. A H1.4 ground goes to L12.1. Bridge L12.5 to L14.5 and return L14.2 to the external supply 0 V. Run a separate protected regulated 5 V branch to the module’s VIN and its return to digital GND after verifying the module rating. Leave 3Vo unconnected. Keep the two amplifier outputs isolated from ground and the DAC. The 3.5 mm jack feeds a line input. Keep any unpowered peripheral disconnected from driven signals.

On the top face, read down the DAC’s nine-pin right side from the jack. Verify that Rout starts at the rearmost row 01 before using these numbers. If it starts lower, shift all row numbers accordingly. Each M-Rxx.5 denotes the outermost right hole on that strip. Verify continuity with all power removed. If the holes are covered, lift only the plug-in DAC and seat it two holes left in the same rows, still straddling the gap. If it cannot seat freely use insulated female jumpers directly on the five marked pins.

| Green mini, top | Pin | Lead | Other end |
|---|---|---|---|
| M-R01–03 | Rout, AGND, Lout | Open | Use the stereo jack |
| M-R04.5 | BCLK | 106 orange | White SYB-46 L02.4 from GP18 |
| M-R05.5 | DIN | 108 yellow | A GP22 directly |
| M-R06.5 | WSEL | 107 white | White SYB-46 L04.4 from GP19 |
| M-R07.5 | GND | 109 black | Supply 0 V |
| M-R08 | 3Vo | Open | Regulator output |
| M-R09.5 | VIN | 110 red | Protected regulated 5 V, connect last |

The shorter left row reads DEEM, PLL, SF0, MUTE, SF1, SCLK from the jack down. Check the actual board’s pull-downs before relying on defaults. The [NXP UDA1334A datasheet, sections 8.1 and 8.6](https://www.nxp.com/docs/en/data-sheet/UDA1334ATS.pdf) specifies low PLL and SCLK for 48 kHz audio, low SF0 and SF1 for I²S, low DEEM for normal response and high MUTE for silence. [Adafruit’s reference breakout](https://learn.adafruit.com/adafruit-i2s-stereo-decoder-uda1334a/pinouts) illustrates the supply and control functions. The module in Jill’s photo is a different PCB.

The proposed firmware uses 48 kHz Philips I²S with two 32-bit slots, 3.072 MHz BCLK and a one-bit delay. When the DAC is fitted, verify a synchronized GP22 output, startup silence, L/R channel order and independent speaker and line mute. Check the three clock loads as they are added. Current firmware support and physical results remain unverified. Keep U17, U19 and U21 empty. The service and Panic candidates on GP26 and GP28 still need electrical checks. Leave the GP27 adapter open and the hub detached pending R50.

## Previous bench records

**Reduced YD bench · 20 December 2026, after R45.** Jill removed B’s OLED, the PIO USB port and its hub. The inventory below predates removal. Treat A’s GP16/17 host route and B’s hub connection as absent. Verify target power independently before using a probe slot, particularly B. Check A’s native PC link and C’s separate native host path to the APC only when needed. A previous hub inventory cannot confirm either path now. Keep the existing wiring and installed probe intact.

For [R82–R85](../orchestration/rounds/PLAN.md#r82--dsp-vm--m--measure-soft-keys-and-duo-on-one-yd), reserve the whole YD bench for one owner. Use digital comparisons, protect media and leave unused pins idle. Record the actual target, limitations and verified silent release with SWD deselected and bridges off. The physical OLED check moves to R61 after commissioning in R52.

**Temporary audio assignment · 19 December 2026 only, Europe/Rome.** Jill permits the assigned operator to use both microphones and speakers today until she says she wants to sleep or withdraws permission. Follow the [live window and stop procedure](../orchestration/rounds/README.md#temporary-acoustic-window) and [load and wiring checks](../probe-hub/docs/bench-build.md#microphones-and-speakers). On closure stop both capture and output. Default to the silent handback below outside the window. No equipment status or firmware change is implied.

**Handback · 19 December 2026.** The installed harness uses a Waveshare RP2040-Zero running **`bench`** and three YD-RP2040 positions. Use the [installed wiring](../probe-hub/docs/wiring.md#minimidi-bench), [interactive map](../probe-hub/docs/bench-map.html), [wire checklist](../probe-hub/docs/bench-wires.csv) and [YD pin definitions](../probe-hub/src/yd_bench.hpp). The original single-Pico commissioning log and the older `hub` and `sides` pinouts describe different setups.

**Isolated RP2350 · 20 December 2026.** Jill connected a headerless board in BOOTSEL. At 03:41 UTC the container saw `2e8a:000f` on `3-3`. This [USB-only target](../orchestration/rounds/TARGET.md) is separate from the RP2040 harness, the probe at `3-1` and the Studio Zero behind C. Only its assigned operator may use it. Recheck the port, full UID and running image before use. Preserve USB serial recovery to BOOTSEL in every deployed image while Jill is away. See the latest R33 handback in the shared history before reusing it. No external RAM is assumed.

**Storage · 20 December 2026.** Jill added a USB drive to the powered hub. Only the positively identified new drive is disposable for R34. Verify the device, hub path, LUN, capacity and filesystem read-only first. Distinguish it from the Studio Zero's USB storage interface. The replacement microSD on A holds sample libraries and an interactive guide. Rediscover that card read-only and preserve every byte. Never extend the USB drive assignment to the SD card, a host disk, a firmware volume or a sound library.

## Acoustic trial

Jill accepts incidental risk to these unmarked speakers and wants to preserve them. Their unknown ratings alone need not block a gentle trial. Use only in the open window with the assigned operator, existing isolated speaker connections and adequate power. Confirm wiring first. The [MAX98357A specifications](https://www.analog.com/en/products/max98357a.html) describe the amplifier. They cannot establish a safe acoustic level or continuous power for these speakers.

1. Prepare a local mute, a short automatic timeout and silence on failure. Start with zero samples, both mics metering and no live monitor route. Check the ambient floor and input headroom. Keep the idle speaker silent.
2. On A and then C separately, send short, smoothly faded midrange bursts starting near digital silence. Increase gradually in small steps with silence between them. Set a conservative test ceiling before the run. Stop immediately on audible roughness, rattling, a jump in harmonics, clipping, signs of stress, unstable power, lost control or Jill's stop request. Do not insist on reaching distortion.
3. For each step record the two mic responses locally only during the test signal. Log source, gain, frame position, RMS, peaks, clipping, harmonics and dropped samples. Review the short clips quietly. Distortion may originate at the mic, amplifier or speaker. Mark uncertain or clipped input as inconclusive. Keep a working setting below the last clean step, never a claimed maximum rating. If clean to the ceiling, report that bound.
4. Mute, verify return to baseline, stop both capture and output and restore the silent image. Keep the run log and summaries. Keep test clips private, out of Git and off public services. Never leave a sweep running unattended.

## Installed firmware and current access

The three YDs now run the same [silent workbench image](../probe-hub/artifacts/probe-hub-workbench.uf2), revision `01604f693d9d`. The [install log](../probe-hub/docs/results/usb-handback.log) records all three verified writes and the USB inventory. On SWD look for `web-A-01604f693d9d`, `web-B-01604f693d9d` and `web-C-01604f693d9d`. The Zero probe is unchanged.

- A answers over UART. Its PC USB device and PIO host were enabled only in the temporary experiments. Expect A to be absent from the PC’s USB device list.
- B accepts short display tags, test patterns and one dim pixel. C starts the native USB host for inventory and APC pad feedback. These functions require the matching role and UID. **Leave both speakers off.** A and C GP18–20 stay idle. TDM, the card, USB audio and both microphones are inactive in this build.
- Jill’s [live workbench](https://ai.dweomyr.it/minimidi/probe-hub/) uses the probe briefly per paired action. Disconnect the operator and stop the [operator service](../probe-hub/experiments/README.md#workbench) before assigning the bench to another session. The default static service can stay available.
- At 02:24:47 UTC all three identities matched, the SWD heartbeats advanced, C reported two controllers and three peripherals, and the displays were clear. SWD was deselected and the three UART bridges were off. The probe showed zero UART overflows and cumulative errors of A 0, B 7 and C 2. Separate follow-ups on B and C each verified 1,000 packets across 100 connections with no new errors.

## What has been verified

- **Probe** · White USB cable, host path `3-1` at handback, 2 MiB flash. The [bench UF2](../probe-hub/artifacts/zero/probe-hub-zero-bench.uf2) matched flash in BOOTSEL. After reboot, build `1.0-bench-6584c859e5bb` reported the expected 12 pins, passed self-test and exposed CMSIS-DAP, one control port and three target UARTs.
- **Main YD** · Grey braided USB-C to the PC, path `5-1`, 16 MiB flash. The [YD fixture](../probe-hub/artifacts/probe-hub-yd.uf2) matched flash in BOOTSEL. After both boards rebooted, three physical UART queries on slot 1 returned `role=A id=0` and the same UID read via USB. Probe counters showed 108 bytes received, 3 sent, zero errors and zero overflows. The slot 1 UART bridge was released and SWD left deselected.
- **All three YDs** · [Physical checks and full UIDs](../probe-hub/docs/verification.md#three-yd-reachability) confirmed A, B and C in slots 1, 2 and 3. Each UART answered three times at 115200 baud. SWD showed advancing heartbeats and the same YD firmware on each board. B had one failed flash read followed by 20 matching reads. All UART bridges were released and SWD deselected.
- **Webcam** · Path `3-2` now belongs to the host camera. Labs receives [read-only frames](WEBCAM.md#verify-a-visible-output). The useful targets are B’s OLED and RGB strip and the APC Key 25 pad grid.
- **Physical experiments** · SWD programming and verification on all three YDs, UART and BOOTSEL recovery on B, 54,000 checked UART replies, I²C discovery, B’s display, strip and mic, six directed TDM paths at 48 kHz, both USB hubs, silent duplex on the separate audio adapter and APC pad lighting. See the [measurements, failures and limits](../probe-hub/docs/quiet-bench-results.md). The earlier UART-only checks above used the original fixture.
- **USB discovery** · [All 30 warm starts on C](../probe-hub/docs/quiet-bench-results.md#usb-discovery-on-c) found all devices at the first check. Two used the new port recovery. Discovery stops after two restarts per attachment. Recheck C’s inventory before pad feedback.
- **[R01 · Both speakers through both microphones](../probe-hub/docs/results/r01/README.md)** · Both mics detected both sources. Early stops at −56 dBFS peak on A and −52 dBFS peak on C leave the limits uncertain. At 12:19 UTC on 19 December the [silent handback](../probe-hub/docs/results/r01/handback.log) verified all three workbench images, GP18–20 outputs disabled, SWD deselected and all UART bridges off. The operator service was stopped. The card and libraries stayed untouched.
- **[R30 · Quiet-room follow-up](../probe-hub/docs/results/r30/README.md)** · Both speakers triggered a 2 kHz warning at −52 dBFS on one mic each. Use −60 dBFS peak as a working reference only for the same short bursts during a new authorized trial. Allow 180 ms for the mics to settle. The [12:33 UTC handback](../probe-hub/docs/results/r30/handback.log) verified silent `01604f693d9d` on all three YDs, GP18–20 outputs disabled, SWD deselected and bridges off. The operator service remains stopped.
- **[Replacement microSD on A](../probe-hub/experiments/README.md#replacement-microsd-on-a)** · On 19 December, A mounted FAT32 at 4 MHz SPI, read guide and sample data, then created and verified `/PHCHECK.WAV` outside the library. The test file remains on the card. By 15:32 UTC A was back on silent `01604f693d9d` with its original flash span verified. B, C and the Zero retained their images. SWD was deselected, bridges off and the operator service stopped.
- **Still open** · Card throughput and sustained streaming remain unmeasured. A–B USB occasionally times out. Physical keyboard input remains untested. Background music limited the R01 distortion measurements.

## Board and peripheral map

Positions follow the [harness sheet](../probe-hub/docs/bench-harness.pdf) with the probe at upper left. The webcam may be rotated. The table describes wiring and intended use. Verify what is fitted, powered and running before testing.

| Probe slot · YD | GP27/GP26 at boot | USB path and local peripherals |
| --- | --- | --- |
| 1 · A, lower left | `00`, ID 0 | Main board. PC USB device. PIO USB host on GP16/17 (D+/D−) toward the black hub and B. SPI1 microSD on GP10–13 (CLK, MOSI, MISO, CS), left microphone, left MAX98357A amplifier and speaker. |
| 2 · B, upper right | `10`, ID 2 | USB device for A’s black hub. Right microphone. 0.96-inch OLED on local I²C0 GP28/29 (SDA/SCL), observed 7-bit address `0x3C`, controller unconfirmed. Addressable RGB strip data on GP14. |
| 3 · C, lower right | `01`, ID 1 | Right MAX98357A amplifier and speaker. Native USB host path to the powered hub for the USB audio adapter/headset, second miniMIDI Zero and APC Key 25. The second Zero is separate from the debug probe. |

The strap pins are local inputs. Both open (`11`) or inconsistent samples select diagnostics. **A role, slot or cable position alone never authorizes programming.** Confirm the full device identity and image for the assigned board. The operator confirmed the black hub’s external supply and reported no VBUS feed from C’s VIN to the powered hub. Both data paths worked as wired. [Keep C’s VIN and VOUT separate](../probe-hub/docs/yd-rp2040-usb-power.md). The [power notes](../probe-hub/docs/bench-build.md#supply-and-usb-connections) cover port limits and reverse-current protection, which the data tests cannot verify. C enumerates its own peripherals.

## Signal ownership

| Link | Assignment |
| --- | --- |
| Probe to each YD | Zero GPIOs in order SWCLK, SWDIO, TX, RX are **26/27/28/29** for A, **3/2/0/1** for B, **6/7/4/5** for C. Zero TX goes to YD GP1, Zero RX to YD GP0. Common ground, no RUN lead. UART at 115200 8N1. |
| Shared I²C1 | YD GP2/3 SDA/SCL. A controls the bus. Application addresses for B and C are `0x31` and `0x32`. B’s OLED uses a separate bus. |
| Shared TDM | A supplies GP8 BCLK and GP9 frame sync. One writer each on GP4 D0 (A), GP5 D1 (B), GP6 D2 (C). Keep outputs released until assigned and synchronized. GP7 D3 is unwired on the YDs. Zero GP7 is C’s SWDIO. |
| Local I²S | Each YD has its own GP18/19 BCLK/WS. GP20 feeds the amps on A and C. GP21 receives the microphones on A and B. Both mics use the left slot on their respective links. See [audio wiring](../probe-hub/docs/bench-build.md#microphones-and-speakers). |

## Earlier test scripts

The USB lab’s `host/deploy.py`, Studio hardware tests and DSP-VM RAM runner assume the previous target on `3-1` and probe on `3-2`. Those ports now lead to the **probe and camera**. Keep those recipes offline on this rig. Preserve their identity checks. The original Probe Hub hardware suite can replace the YD role firmware with a different fixture. Use the [current operations guide](../probe-hub/docs/operations.md#long-edge-wiring-and-yd-roles) for the installed harness.

## Using the bench

All worktrees share the same devices. Only the session Jill assigned to the bench may drive hardware. Other sessions can read the webcam and run offline tests. Keep the physical setup and camera position as installed.

1. From the checkout root, run `labs/probe-hub/host/probe list` to rediscover the current probe and its control and target ports under `/dev/lab-serial/`. Linux addresses and tty numbers can change. Both boards reported the same generic ROM serial in BOOTSEL. Match USB path, current bus/address and flash ID before any action. See [USB selection](USB.md).
2. In an assigned session, check `status`, `info`, `version` and `pins N` with the discovered probe serial. Stop on busy, wrong profile, mismatched pins or uncertain power. Follow the [per-slot UART check](../probe-hub/docs/operations.md#long-edge-wiring-and-yd-roles) only for the assigned powered pair. Verify the UID and role. Leave all other slots alone.
3. For visual tests follow the [camera procedure](WEBCAM.md#verify-a-visible-output). Record the build, slot, identity, commands, observed results and what remains unverified. Release any bridge you enabled and return the agreed firmware and idle state. Preserve the probe, slot registry and user data. Check the [programming limits](../probe-hub/docs/operations.md#fixed-slot-programming) before any authorized flash.

[Technical background and proposed tests](../orchestration/bench-technical-sources.md) cover discovery, storage, transport and recovery. Update this handback when wiring or verified capabilities change.
