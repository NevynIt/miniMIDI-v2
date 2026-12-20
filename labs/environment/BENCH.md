# Shared miniMIDI bench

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
