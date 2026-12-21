# Installation, operation and recovery

**For the wired R9 panel, follow the [four-port procedure](../bringup/README.md) and [Delta UART updater](../bringup/update/README.md).** The commands below are for the former three-port rig. Its historical probe serial `5044466888A8CC1C` now identifies the compute Zero on P3. Sending a probe image to that board would remove its resident updater.

## Requirements

Use a Linux account with access to the assigned probe's USB and tty devices. Run from `labs/probe-hub`, with Python 3.11, pyserial 3.5, picotool 2.1.1, OpenOCD 0.12.0 with `interface/cmsis-dap.cfg` and `target/rp2040.cfg`, and GDB with ARM support. The Labs environment provides the runtime. PyUSB 1.3.1 with libusb is optional for raw DAP tests. No mounted mass storage, target USB, network debug service or Python daemon is required.

```sh
export PATH="$PWD/host:$PATH"
probe list
picotool version
```

`list` reads Linux sysfs and prints a JSON object per candidate. It distinguishes stock debugprobe, ROM and hub firmware. Hub device paths are ordered control, Target 1, Target 2, Target 3 using the interface associations, labels and actual tty children. It looks under `/dev/lab-serial` and `/dev`. If the four CDC nodes do not appear, check Linux cdc_acm and access to the assigned port. Never guess a tty number. Use `--serial` when several hubs are present.

## First installation

**The assigned Zero has completed [first installation](commissioning.md).** Use [normal updates](#normal-upgrade-and-downgrade) for subsequent installations. The steps below document the original handoff for a stock probe.

Before installation the Zero reported `2e8a:000c`, `Debugprobe on Pico (CMSIS-DAP)`, bcdDevice 2.31 and serial `5044466888A8CC1C` at Linux port `3-2`. USB confirmed one DAP function and one UART. Its descriptors have no SDK reset interface. The stock UART treats 1200 as a baud setting. A directed picotool query could not communicate with this running firmware as a ROM device. See the [source review](design-review.md#first-installation-and-recovery).

The exact original bytes could not be read through the stock DAP port, which addresses the Pico. The original contents were released for replacement. The [unmodified upstream recovery image](../artifacts/baseline/debugprobe-v2.3.1-pico.uf2) reproduces the Pico configuration of the working baseline, including GP0/1 stdio and GP25 LED assumptions. It is not a dump of this Zero. The [control-only rescue image](../artifacts/zero/probe-hub-zero-rescue.uf2) is a separate rollback candidate. The rescue image passed two physical downgrade and recovery cycles. The retained upstream image has only been build-checked. Keep the physical buttons accessible.

1. With the assigned stock probe still running, record its route once. For another bench substitute the assigned serial throughout.
2. On the **Waveshare Zero only**, leave the USB cable in its original port. Hold **BOOT**, press and release **RESET**, then release **BOOT**. Keep the Picos powered. No file copying is needed. The ROM has a new USB address and a generic serial.
3. Install rescue with its adjacent `.sha256` and verify its identity, idle pad masks and diagnostics. Then use normal USB update to install the full hub.

```sh
SN=5044466888A8CC1C
Z=artifacts/zero/probe-hub-zero
probe --serial "$SN" prepare                  # step 1, before the buttons
# Perform step 2 here
probe list
probe --serial "$SN" --timeout 20 install "$Z-rescue.uf2"
probe --serial "$SN" version
probe --serial "$SN" diagnostics
probe --serial "$SN" --timeout 20 update "$Z-hub.uf2"
probe --serial "$SN" selftest
probe --serial "$SN" pins 1
```

The hub image should return `1.0-hub-1a19c9020ddc` for this release. The rescue version is `0.1-rescue-1a19c9020ddc`. The automatic updater only accepts Zero hub images with a single board/build marker, contiguous RP2040 UF2 pages in range and matching checksum. A checksum detects accidental mixups and damage. Use trusted sources for binaries and sidecars.

## Long-edge wiring and YD roles

Use the [bench UF2](../artifacts/zero/probe-hub-zero-bench.uf2) and its adjacent [checksum](../artifacts/zero/probe-hub-zero-bench.uf2.sha256) for the [installed harness](bench-harness.pdf). **All three slots changed.** Keep SWD and UART idle on the earlier hub and sides images. End debug clients, turn off any enabled UARTs and deselect before changeover. Do any rewiring with all supplies removed. Check ground continuity and header order before powering the connected boards together.

**Before connecting targets**, you can install the [bench UF2](../artifacts/zero/probe-hub-zero-bench.uf2) directly on the Waveshare RP2040-Zero probe. Hold BOOT while connecting the isolated probe to the PC, release BOOT and copy just the UF2 to RPI-RP2. Allow the probe to reboot and the drive to disappear. Unplug the probe before wiring. The following update command is unnecessary if the probe already reports the expected bench version.

The working hub can request BOOTSEL over USB. Once wiring is finished, run from the lab directory with the PATH above. Confirm the probe serial with `probe list` and set `SN` to that value. Check idle status before updating. These commands load only the probe.

```sh
probe --serial "$SN" status
probe --serial "$SN" --timeout 20 update artifacts/zero/probe-hub-zero-bench.uf2
probe --serial "$SN" info
probe --serial "$SN" version
probe --serial "$SN" selftest
for n in 1 2 3; do probe --serial "$SN" pins "$n"; done
```

Expect `profile=bench`, build `1.0-bench-6584c859e5bb`, 12 unique signal pins and `run=255 run_enabled=0` on all three slots. Confirm the following [Zero GPIOs](wiring.md#long-edges-only) before selecting any target. B’s two blue probe wires serve different functions. Zero GP2 is SWDIO and Zero GP1 receives UART. The blue wire on YD GP2 is I²C SDA. Check the orange CK and yellow IO plugs on A and C against the board labels.

| Slot | swclk | swdio | tx to YD GP1 | rx from YD GP0 | uart |
|---|---|---|---|---|---|
| 1 · A | 26 | 27 | 28 | 29 | pio |
| 2 · B | 3 | 2 | 0 | 1 | uart0 |
| 3 · C | 6 | 7 | 4 | 5 | uart1 |

For the first target load, use [one verified 5 V charging port on the powered hub](bench-build.md#supply-and-usb-connections) for B and C. Leave both hub data paths and the amps disconnected. The [lower USB breakout](bench-build.md#a-hosts-b-through-the-black-hub) takes external 5 V even while A is off. Keep that port away from PC USB. Include the strip and any black hub load in the charging port budget. The YD fixture leaves the strip data pin inactive. Check for grounded ID inputs before starting unknown firmware. If the original Pico has been replaced, follow the [fixed slot procedure](#fixed-slot-programming) before programming the new YD. Preserve the other IDs. A profile change alone does not change board identities.

```sh
# For each assigned, wired and powered YD, set n to its physical slot.
n=1
probe --serial "$SN" --timeout 20 flash "$n" artifacts/probe-hub-yd.elf
```

The same [ELF](../artifacts/probe-hub-yd.elf) or [UF2](../artifacts/probe-hub-yd.uf2) works on all three YDs via SWD. To install **before wiring**, connect just one standalone YD at a time to the PC by USB with external power disconnected. Hold BOOT as you plug in, release it and copy the YD UF2 onto [RPI-RP2](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html). The drive disappears as the application starts. There is no application USB serial port. Skip the SWD installation if the board already has this firmware.

Power off, fit the [local jumpers](bench-build.md#one-image-three-hardware-roles) and power up. On each YD, ground both GP26 and GP27 for A, only GP26 for B or only GP27 for C. Leave the other ID inputs open.

```sh
for n in 1 2 3; do
    probe --serial "$SN" uart "$n" on
    probe --serial "$SN" --timeout 2 role "$n"
done
```

The [fixture](../src/target.cpp) reads the [role inputs](../src/yd_bench.hpp) twice, 500 µs apart after a 500 µs settling delay. Expect `role=A id=0`, `role=B id=2` and `role=C id=1` for this layout. Both open or disagreeing samples give `role=- id=3`. Reboot to resample. The fixture keeps application pins inactive for all four codes. USB host, audio, storage and UI need application drivers.

### YD commands over UART

The installed [workbench build](../artifacts/probe-hub-workbench.uf2) `01604f693d9d` and the original UART build `1cde8cb4424d` both support the commands below. The earlier YD fixture supports only the identity query. Close any monitor on the chosen port first. Use slot 1 for A, 2 for B or 3 for C. For example, to restart B and check it again after startup, run these commands from the lab directory.

```sh
host/probe uart 2 on
host/probe yd 2 id
host/probe yd 2 reboot
host/probe role 2
```

`yd 2 id` and `role 2` both return the jumper role, decimal code and flash UID. Even an unstrapped board (`role=- id=3`) responds to every command. The CLI queries the identity before either reset and checks the UID against saved SWD slots when available. It holds the same UART open, leaves the slot registry unchanged and never selects a debug route. On a new bench, check the reported roles against the wiring first.

Use **`host/probe yd 2 bootsel`** only when you want B to wait in the [ROM USB loader](https://www.raspberrypi.com/documentation/pico-sdk/runtime.html#rom_reset_usb_boot). Bare `probe bootsel` and `probe reboot` act on the **Zero**. An acknowledgement means the target accepted the request. The CLI does not retry if the reply is lost.

In BOOTSEL the YD stops answering UART. Only a PC with a USB data path to **that YD** can see its RPI-RP2 drive. The probe does not forward USB devices. B and C normally have no such path. Leave their hub wiring alone and use `host/probe --timeout 20 flash 2 artifacts/probe-hub-yd.elf` over SWD to program B directly. To exit the loader without writing, release BOOT and press RST or use `host/probe reset 2` over SWD. No RUN jumper is needed.

For a serial terminal, open the target CDC port reported by `probe list` after enabling its bridge. See the [YD UART commands](protocol.md#yd-target-uart) for exact bytes. `probe monitor` is read-only.

### Installed silent workbench

The [operator page](https://ai.dweomyr.it/minimidi/probe-hub/) and local helper use the same commands. From the lab directory on the assigned bench, `printf 'check\n' | python3 host/bench.py` checks all three UIDs and reads C’s inventory. Each invocation takes one request, verifies the probe profile and target identity and releases its UART bridge. Use `echo1`, `echo2` or `echo3` for ten checked frames. See [build, operation and shutdown](../experiments/README.md#workbench).

| Board | Example requests to the helper | Limits |
| --- | --- | --- |
| B | `tagMIDI`, `frame`, `grid`, `ledG10`, `clear` | 1–4 uppercase letters or digits, strip index 00–21 in R, G or B. Display and pixel each expire after 20 s. |
| C | `devices`, `padR00`, `padB39`, `padOff` | Requires a recognized APC for pad output. One pad at a time, 00–39, 15 s timeout. |

After restarting C, check `devices` around 3.6 s and again at 8 s if an entry is missing. The host can retry discovery twice on the affected hub port. After that it leaves the missing device unavailable. Check for the APC before sending pad commands. See the [startup trials](quiet-bench-results.md#usb-discovery-on-c). A’s USB modes and the shared TDM test require the separate experiment firmware. Neither speaker is enabled.

## Daily use

```sh
probe status
probe select 2
probe status
probe deselect
probe --timeout 20 flash 2 firmware.elf
probe debug 2
# In another terminal while the server is running
gdb-multiarch firmware.elf -ex 'target extended-remote 127.0.0.1:3333'
```

- `flash` and `debug` acquire and clean up their own route. They accept an idle selection of the same slot and refuse an existing selection of another slot. A long-lived GDB server owns the slot until stopped. Use GDB detach if intentional resume is wanted. Stop the foreground server with Ctrl-C. The CLI disables telnet and TCL and binds GDB to loopback. GDB flash programming and the OpenOCD flash map are disabled in this mode. Use `probe flash` to retain identity checks.
- A manual `select` reserves a route for external tools. An operator using raw USB must exclude other clients for the whole operation, including disconnect/reconnect gaps. Use `deselect` when done. A quiet session never expires. `status` and `diagnostics` may run during a managed session.
- `probe reset 3` uses the [SWD watchdog sequence](architecture.md#debug-and-reset). Verify the target heartbeat or application startup separately. `probe release force` is for a dead session. It neither resumes nor resets the old target. If a debug reply is orphaned the device can re-enumerate. Reopen by serial and check `status`. Reflash an interrupted target only on its original confirmed slot.
- Confirm the [wiring](wiring.md) before `probe uart 1 on`. Use `probe monitor 1` for a raw 115200 receive stream or a terminal on that slot's discovered CDC for bidirectional traffic. End the monitor with Ctrl-C. `probe uart 1 off` releases the pair. `probe diagnostics 1` reads counters. `probe log 0` reads the latest event. Script UART enable after a reconnect for confirmed pairs. Routine selection and target resets do not disable other bridges.
- The CLI time limit defaults to 10 seconds per transaction, child or discovery window, adjustable with `--timeout`. A running debugger and monitor deliberately remain open. Exit 0 means success, 2 invalid request, identity, discovery or precondition, 3 busy, 4 explicit timeout and 5 transport, tool or device error. Tool errors go to stderr. Check status and the physical identity before repeating any interrupted mutation.

### Fixed slot programming

Use RP2040 ARM ELF32, contiguous standard RP2040 UF2 or raw binary from `0x10000000`, up to 2 MiB. Boot code must match the target flash. The CLI pads the final sector, overwrites gaps in the programmed span and leaves subsequent sectors alone. It does not preserve previous firmware. Slot mapping is learned at first programming and stored in `~/.local/state/probe-hub/<serial>.slots.json`. A conflicting or duplicate flash UID refuses the write. Keep that state for unattended runs. Routine selection and debugging trust the fixed wiring and do not interrupt a target just to read its ID.

OpenOCD halts both cores and runs [the SRAM helper](../host/agent.c) on core 0. The helper uses the target boot ROM to leave XIP, issue flash command 4Bh and restore XIP. The comparison occurs inside each erase/program invocation as well as on the host. A 64 KiB maximum chunk is read back byte-for-byte before advancing. After successful verification the host programs the target watchdog. This works without an OpenOCD flash-part table entry. A failed check can leave the cores halted, the watchdog disabled and SRAM changed. Flash identity checks protect persistent programming, not the preflight halt. This workflow assumes RP2040 targets with unique readable flash IDs.

For an intentional replacement, identify the assigned physical slot, disconnect the previous target and confirm the replacement is the only board on those leads. With all probe clients stopped, back up the serial’s slots file and remove only the retired slot entry. Preserve the other IDs. The next flash learns the replacement UID. Do this only for an acknowledged board swap. Changing the ID jumpers never requires it.

## Normal upgrade and downgrade

This example uses the **original harness**. Use the [bench image and changeover procedure](#long-edge-wiring-and-yd-roles) for the installed three-YD setup. Disconnect the affected leads with power off before using another wiring profile.

```sh
probe status
probe diagnostics
probe --timeout 20 update "$Z-diagnostic.uf2"
probe --timeout 20 update "$Z-rescue.uf2"
probe --timeout 20 update "$Z-hub.uf2"
probe reboot
```

End debug sessions and deselect first. Each automatic update verifies the image, obtains the exclusive lock, records the physical path, bus, old address and probe serial, checks idle status, requests BOOTSEL and validates the acknowledgement. Firmware disables bridges and releases target pins. The restart path checks configured output enables and pulls and waits for CDC TX completion. It calls `rom_reset_usb_boot(0,0)`. A new ROM device must appear on the original port. The normal handoff also requires an address change.

The updater checks routing just before each direct picotool invocation. It supplies **bus, address and the original flash ID** to every device command. The pinned [picotool implementation](https://github.com/raspberrypi/picotool/blob/2.1.1/picoboot_connection/picoboot_connection.c#L195-L205) checks RP2040 flash identity on the same USB handle as the load. A different bootloader elsewhere is ignored. Ambiguous routing stops before any helper. Reading the ID on a uniquely routed ROM uses a volatile helper. A wrong UID prevents any flash erase or programming. Verification includes `load -v -x`, rediscovery on the same physical port, all four CDC interfaces, original serial, full reported build and `SELFTEST`.

## Interrupted update

The journal is `~/.local/state/probe-hub/<serial>.update.json`. `PROBE_STATE` may relocate both state files. The updater writes a temporary file, fsyncs and renames it, then fsyncs the directory. Locks remain per-serial in `/tmp` regardless of this setting.

| Observed state | Recovery |
|---|---|
| Hub running after missing acknowledgement | Check `info`, `version`, `status` and `selftest`. Start a new update only from a verified idle hub. |
| Acknowledged BOOTSEL or manual handoff, before any write | `probe --serial "$SN" --timeout 20 install "$Z-hub.uf2"`. An update that specified an image pins its digest. |
| Assigned ROM still present after interruption, including incomplete programming | `probe --serial "$SN" --timeout 20 recover "$Z-rescue.uf2"` explicitly chooses a recovery build. It rechecks the saved route and flash ID. |
| Wrong returning build, failed self-test or no working USB | If control still works, update a verified idle hub. Otherwise use the physical buttons on the original port and the explicit recovery command with the saved journal. |
| Unknown route, missing journal, conflicting IDs or ambiguous devices | No automatic write. Re-establish physical ownership. Never use global forced picotool reset, an arbitrary tty or the first ROM device. |

`probe bootsel` and `install` expose the two stages separately. `recover` also supports a lost acknowledgement or a previously verified installation after physical BOOTSEL. On erased flash, [picotool may omit the displayed ID](https://github.com/raspberrypi/picotool/blob/2.1.1/main.cpp#L2620-L2630). Explicit recovery checks for two identical initial pages with a separately filtered read. UID matching inside picotool still applies to every command. There is no blind retry, automatic rollback bank, or assumption that SRAM survives power loss.

For a last-resort return to the original Pico debugprobe configuration, keep only the original debug header wiring. Remove any additional signal leads with supplies off. With the assigned Zero in ROM on the saved port, run `probe --serial "$SN" --timeout 20 restore-stock`. This is a separate recovery command that accepts no filename. It checks the exact retained upstream image digest, reuses all ROM identity checks, verifies the write and expects the stock product, original serial and bcdDevice 2.31. Stock firmware gives up the hub control path, so physical BOOTSEL is needed again. The ordinary updater rejects stock UF2s.

The [SDK reset interface](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/pico_stdio_usb/reset_interface.c) and 1200-baud shortcut would add an uncoordinated reset path bypassing the idle check, signal release and control acknowledgement. The hub omits both. **A complete firmware or USB failure can require physical BOOTSEL.** The watchdog can restart software but cannot guarantee recovery of a bad image.

## Development

The build checks exact dependency revisions. In the Labs checkout use `PICO_SDK_PATH=/opt/pico-sdk` and `DEBUGPROBE_PATH=/reference/debugprobe`. For a separate checkout initialize the listed submodules at their pinned revisions. No reference files need editing.

| Dependency | Pinned version |
|---|---|
| [debugprobe](https://github.com/raspberrypi/debugprobe/tree/debugprobe-v2.3.1) | `39e3c8d15ba36cd607a276d7dfe23bde03e88be0` |
| [FreeRTOS kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel) for baseline | `682f0515c984da0ef283b12e99791e5ab7b41034` |
| [Pico SDK 2.1.1](https://github.com/raspberrypi/pico-sdk/tree/2.1.1) | `bddd20f928ce76142793bef434d4f75f4af6e433` |
| [TinyUSB](https://github.com/hathach/tinyusb) | `86ad6e56c1700e85f1c5678607a762cfe3aa2f47` |

Use CMake, Ninja, GNU Arm Embedded 12.2.1, picotool 2.1.1, a native C++17 compiler and Emscripten 3.1.64. `tools/release.sh` uses the most recent commit touching the firmware or its build script as the release revision. The target and YD fixtures each use their own source revision. Use the individual commands below to reproduce the bench builds. The later internal loopback test adds a compile-time path outside these profiles. A single `tools/build.sh` uses HEAD unless `HUB_REV` is set. Use a clean source revision for release binaries. Keep each known-good UF2 together with its checksum and corresponding source revision.

```sh
tools/baseline.sh
tools/release.sh
python3 tools/resources.py
# Individual components
tools/agent.sh
HUB_REV=6584c859e5bb tools/build.sh bench
HUB_REV=d90b642662ab tools/build.sh sides
HUB_REV=1cde8cb4424d tools/build.sh yd
tools/build.sh target
tools/build.sh pio1
tools/web.sh
tests/offline.sh
```

The [Zero artifacts](../artifacts/zero/) include UF2, checksum and ELF for `bench` (installed), `hub` (original default), `sides` (earlier long-edge layout), `rescue` (control only), `diagnostic` (longer event log), `pio1` (Target 1 serial on PIO), `led` (GP16) and `run` (optional RUN on all slots, unsuitable for the current wiring). The [RP2040 target fixture](../artifacts/probe-hub-target.uf2) uses generic 03h boot2. The two stock demos run a simulator over USB. Keep these roles separate.
