# Re-enter BOOTSEL over the same cable

**Handback on 20 December 2026 at 04:01:49 UTC** · Port `3-3` released. The installed `fm33` was idle, silent and confirmed at 150 MHz. The full chip ID is `E5948D0BD2389D08`. [Verification log](results/handback.txt)

## Next authorized operator

Use this only under a new exclusive assignment on the same isolated USB port. Check wiring, power, ownership and the stop signal first. The original slot has ended. The helper needs Python 3, pyserial, picotool 2.1.1 and host permissions on the assigned USB and serial nodes.

From `/workspace/labs/dsp-vm` while the application is idle, run

```sh
python3 labs/dsp-vm/r33/board.py bootsel
```

This checks the firmware identity and sends the ASCII line `BOOTSEL\n` at 115200 baud. It waits for `R33 BOOTSEL`, closes serial, then checks the new ROM address, chip, model and flash. **Stop here to leave ROM accessible for flashing.** The helper never flashes an image.

To bring this exact image back from ROM, run

```sh
python3 labs/dsp-vm/r33/board.py resume
```

This verifies the installed application digest and the absence of a partition table before ARM reboot. It opens the newly enumerated CDC device, checks `INFO`, sends `KEEP\n` once and confirms `confirmed=1`. Use `status` for identification in idle CDC or `verify` to check the application from ROM without booting it. On a fresh power cycle without confirmation, wait for ROM and use `resume`. Closing the serial port after confirmation is fine.

[board.py](board.py) binds every transition to `3-3`, the full chip ID, the USB mode and current device numbers. A saved tty name or USB address can point to another board. A mismatch means stop and investigate. Do not use global resets, a probe, a mass-storage copy or a generic forced reboot.

## How recovery stays available

[recovery.cpp](recovery.cpp) schedules a delayed ROM BOOTSEL reboot before clocks, constructors, USB and the benchmark. The watchdog retains the ROM's destination. Only the healthy idle loop with a configured host and an explicit `KEEP` refreshes the 10 s countdown. The render and bounded serial transfers never refresh it. The device exposes CDC only. Nothing plays on startup.

- **No host confirmation.** The installed image returned to verified ROM in 11.207 s, including host and enumeration time.
- **Stalled CPU.** The RAM rescue image deliberately disabled interrupts and hung. ROM came back in 11.191 s and 11.216 s with the two builds. The installed image omits the deliberate stall command.
- **During a take.** The port owner can send `STOP\n` to abort at a block boundary or `BOOTSEL\n` directly to enter ROM. The latter took 0.692 s to verified ROM during a 36-voice render. Do not open a second serial client. Two round trips from the installed image ended in verified CDC, one from idle and one mid-render.

This covers a missing client, a stalled benchmark and the tested software reset. It depends on a working ROM, watchdog, power, cable and intact startup code. A future replacement must keep its own recovery path and prove it from SRAM first.

## What was written

The RP2350 reported QFN80, ARM, secure boot off and 16 MiB flash. The chip identity came from ROM device info and the firmware's unique ID. The PCB model and external RAM remain unconfirmed. USB power declarations were 50 mA in ROM and 100 mA in CDC. We did not measure current.

1. Before loading anything, `picotool save -a -v` preserved all 16,777,216 bytes under `~/.local/state/minimidi-r33/E5948D0BD2389D08/` as `original.bin` with `original.sha256`. Both this directory and the padded `installed.bin` stay private.
2. RAM-only `rescue` proved the explicit return, unopened fallback and stall recovery. RAM-only `ram33` added the actual job. [board.py](board.py) checks every UF2 block, address, family and digest before these trials.
3. [commission.py](commission.py) records the one-time installation. It rechecked the original sectors and loaded the verified raw binary padded with FF over only the first 14 sectors at `0x10000000`. The SDK's flash UF2 included an extra absolute block at `0x10ffff00` in an occupied sector. That file was never installed. The build disables flash UF2 generation.
4. A complete readback verified all 16,719,872 bytes beyond the application against the original. The final sector stayed intact. No OTP, security, partitions, settings or wiring changed. The readback and application digests are in the log. The commission script refuses to overwrite an existing backup or repeat the installation.

**Original firmware restoration** would replace the tested recovery code. Leave the confirmed image installed as Jill requested. If she later requests the original with an operator present, enter ROM as above, verify the same UID and application, validate the backup against the logged SHA-256, and confirm the rest of flash still matches. Extract only its first 57,344 bytes privately. In the same locked and identity-checked picotool session, load that span at `0x10000000` with verification. Read back the entire flash and require the original digest before any reboot. If anything differs, remain in ROM. The original firmware's remote recovery and startup behavior are unknown.
