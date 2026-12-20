# R34 · Studio from external storage

**Hold for the physical transfer and full inventory.** The two RP2040 links save **770,932 bytes** for this kit. The FAT16 file-backed implementation served the original Studio page, replaced it and recovered from faults. The drive was identified but never written. Studio Zero stopped enumerating during read-only discovery. See [handback](handback.txt) before any new physical assignment.

## What was measured

Both Release links use Arm GCC 12.2.1, the Pico RP2040 SDK bddd20f9 and the same UART transport, 2 KiB buffer, MIDI workload, checksum and error page. Only the external build includes the TinyUSB host, hub, MSC, identity checks and read-only FatFs. This compares page-serving firmware. It excludes the separate Studio synth, audio and USB device stack. Neither linked image was installed.

| Bytes | Embedded | External |
|---|---:|---:|
| Flash through __flash_binary_end | 820,184 | 49,252 |
| Static SRAM through __bss_end__ | 3,688 | 12,976 |
| Stack reservation | 8,192 | 8,192 |

The original 755,114-byte START.HTM plus APC.HTM, AFTER.MMS, GLASS.TXT, QUIET.LUA, manifest and six lengths total 810,786 bytes. Net extra code and data cost 39,854 bytes. The difference saves 770,932 flash bytes and costs 9,288 static SRAM bytes. The link measurements include initialized data in both memories. Stack reservation is a budget. Board peak RAM remains unmeasured. No RP2350 or PSRAM was used.

[31 new desktop processes per build](timing.csv), with warm host caches possible. Each serves one snapshot into a pipe. The external executable runs the same FatFs on a regular 16 MiB image. Timing starts before checking and mounting that file and ends at output flush. The first page time is the first 2 KiB HTML payload after the manifest. Desktop peak RAM is process VmHWM including code and libraries, excluding the receiver and browser.

| Desktop measurement | Embedded | External |
|---|---:|---:|
| First run, first HTML / complete kit (µs) | 70 / 6337 | 41 / 6131 |
| First HTML p50 / p95 / max (µs) | 58 / 64 / 70 | 88 / 117 / 131 |
| Whole kit p50 / p95 / max (µs) | 6337 / 8054 / 8329 | 6411 / 7398 / 8527 |
| Max individual file-backed disk read (µs) | — | 8 |
| Worst MIDI dispatch delay (µs) | 50 | 14 |
| MIDI dispatches at least 1 ms late | 0 | 0 |
| Peak process RAM (KiB) | 2248 | 1468 |
| Chromium local navigation once (ms) | 31 | 35 |

**The receiver can stall the sender.** A first shell pipe check delayed 18 events. In [15 paired v2 trials](pipeline.csv) a blocking sender starting alongside Python missed 231 deadlines, with 17,821 µs worst lag. The default now checks MIDI while waiting for pipe space. With the same cold receiver this took 25,064 µs median, 101 µs worst MIDI lag and zero misses. With a ready reader the median fell to 8,704 µs and worst lag to 11 µs. Every transfer matched. Host scheduling can still introduce stalls.

The [MIDI test](service.hpp) dispatches alternating timestamped three-byte note-on/off packets every millisecond to an internal 24-note pattern and checks active state after another 20 ms. No physical MIDI or sound. The R13 stress model charges one successive measured sequential SF2 service time per FatFs request, including smaller metadata reads. The 420 waits total 471,328 µs with a 6,911 µs peak. Blocking delayed 51 events by at least 1 ms, worst 6,380 µs. Polling every 50 µs during waits reduced worst lag to 49 µs and missed zero. This clock models waits alone. SD data supplies the delays. USB latency, enumeration gaps and physical MIDI jitter are open.

## Offline use

Run from labs/object-store/r34 on this Labs host with Node Playwright, Chromium, CMake, Ninja, Arm GCC, host GCC, Python 3 and PICO_SDK_PATH set.

```sh
bash run.sh
```

[run.sh](run.sh) prints a private output directory. Set STUDIO_DIR to the USB Descriptors build/studio directory if different (labs/usb-descriptors 8919e89, make studio-pack). TinyUSB dae3f9a is under Probe Hub build/tinyusb-next. Override with PICO_TINYUSB_PATH. The build reuses Probe Hub's workbench host fixes, R19's C-only discovery approach and Studio's already packed files. It does not use miniMIDI mod_config flash records. Run only offline. No upload or device command is part of the script.

The tested updated kit on this checkout is local/miniMIDI, ignored by Git. Recreate it as snapshots/updated in the printed directory. [Updated hashes](updated-manifest.txt) cover every payload. The original starts with SHA-256 ce01359a377d41ae6397b36abd4c3955333552055334593472dcdc625d543433. USB v2 adds a Quiet Lua example beside the editor. The offline browser test disables audio and device APIs, changes a draft, switches tabs, checks draft persistence, opens the linked APC page and verifies the new example against QUIET.LUA. It never simulates, connects, plays or executes the score.

[experiment.py](experiment.py) checks identical embedded and external v1 wire bytes. A new FAT16 image changes the page and manifest without a rebuild. The same executable reads v2, then v1 in fresh runs. It verifies the executable and target binary stayed unchanged. Missing image, damaged page and removal by closing the image after 40 reads each returned failure, discarded partial data and kept MIDI ticking. Truncated, extended and corrupted frames fail at the receiver. Host ASan/UBSan checks of healthy, corrupted and removed media passed. No hot remount claim. USB detach invalidates the device session.

## How a computer receives Studio

C's native USB port is the **host** of the powered hub. The computer cannot directly mount its peripherals. Studio Zero is another downstream device with its own MSC. No changes were made to its drive. The proposed bench route uses C UART0 through slot 3 of the separate debug probe to the computer. A single S request starts the read-only response. At 115200 baud 8N1, the 811,596-byte v1 transfer alone needs at least 70.45 s. This is a slow bench route and the physical transfer is unverified.

[receive.py](receive.py) takes one complete captured response on stdin and a new destination directory. For example, with OUT set to the private build directory, run the file-backed transport without any hardware.

```sh
"$OUT/external" "$OUT/kit/2/disk.img" wall | python3 -B receive.py "$OUT/desk"
```

The computer opens desk/START.HTM locally. The six fixed files arrive in manifest order, manifest first. Each record is a little-endian 16-bit length and up to 2048 bytes. Zero ends a file with a little-endian CRC32. 65535 aborts the bundle with a length-prefixed fallback page. The receiver checks the whole manifest, lengths, CRCs and SHA-256 before renaming a staging directory. It only reports a static error on failure. The manifest checks consistency, not publisher identity. Use trusted kits. Publish no partial snapshot and keep one filesystem writer with readers detached during replacement.

Without a computer, the modeled controller can dispatch local MIDI events, but no browser or PC download runs. The installed silent rig remains unchanged. No autonomous playback, power-disconnect test or simultaneous USB host/device operation was attempted.

## Physical evidence and hold

[Discovery](discovery.txt) compares with labs/usb-descriptors/r19/results/inventory.csv. C saw both 0bda:5411 hubs. Studio cafe:4052 was on the nested hub port 4, interface 7 for MSC. The sole addition was root hub port 3, 8644:800b revision 0100, USB Flash Disk, 100 mA descriptor, 32-byte configuration, interface 0 class 08/06/50, one LUN (0), serial fingerprint 0f5357ea. Addresses are transient. FAT16 volume b470241c starts at sector 32 with 64 sectors per cluster. Capacity 3,915,776 × 512 bytes. No existing miniMIDI entry. The discovery log combines the identification and a later no-data synchronization check. SYNCHRONIZE CACHE(10) returned illegal request 05/24/00. No filesystem mutation, WRITE command, formatting or power change occurred.

Only C ran temporary SRAM discovery code. The physical variants included a no-data synchronization diagnostic. The retained discovery build has read-only storage support. The subsequent warm start found only the hubs in the temporary host. Installed C later saw the flash drive on port 3 and two descriptor retries, with Studio missing. A controlled C restart and an extended discovery attempt did not restore it. Cause unknown. R20 reported a prior Studio discovery loss. Leave recovery to Jill under a fresh assignment.

Bench released 04:34:13 UTC Dec 20. A/B/C 01604f693d9d matched 49,152 flash bytes each, UIDs and heartbeats checked, GP18–20 and PIO idle. Probe E6625887D3712437 idle epoch 1797, UART bridges off, no new errors or overflow. C reported 2 hubs, 1 adapter, **0 Studio**, 1 APC. No audio, microphones, SD, other media, isolated RP2350 or installed firmware changes.

Remaining proof requires a fresh assignment, restored inventory, stable read-only re-identification and a supported clean release procedure. Then verify physical loading, independent reread, update, board peak RAM, USB timing under MIDI and final full inventory. No write fixture is enabled in this checkout.
