# R34 · Studio from external storage

**Serving Studio from a FAT16 file saved 770,932 bytes of RP2040 flash** after the USB host, storage drivers and fallback. The disposable drive holds the tested USB v2 kit in miniMIDI. C read and verified it in 1.26 s. Sending it through the debug probe took 70.59 s. For a faster user experience, use a faster computer-facing link or cache a verified snapshot on the PC.

The original and updated kits [matched the expected wire bytes](usb/wire.sha256). C served both without a rebuild or reflash between versions. A new read-only USB session returned the same updated kit. [Offline Chromium](usb/browser.txt) verified edits and linked pages on all three received copies. The silent bench was [released](usb/handback.txt). C is back on the installed inventory firmware, so the temporary file service is no longer active.

## What was measured

Both Release links use Arm GCC 12.2.1, the Pico RP2040 SDK bddd20f9 and the same UART transport, 2 KiB buffer, MIDI workload, checksum and error page. Only the external build includes the TinyUSB host, hub, MSC, identity checks and read-only FatFs. This compares page-serving firmware. It excludes the separate Studio synth, audio and USB device stack. Neither linked image was installed.

| Bytes | Embedded | External |
|---|---:|---:|
| Flash through __flash_binary_end | 820,184 | 49,252 |
| Static SRAM through __bss_end__ | 3,688 | 12,976 |
| Stack reservation | 8,192 | 8,192 |

The original 755,114-byte START.HTM plus APC.HTM, AFTER.MMS, GLASS.TXT, QUIET.LUA, manifest and six lengths total 810,786 bytes. Net extra code and data cost 39,854 bytes. The difference saves 770,932 flash bytes and costs 9,288 static SRAM bytes. The link measurements include initialized data in both memories. Stack reservation is a budget. The physical peak below is for the SRAM reader. No RP2350 or PSRAM was used.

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

The [MIDI test](service.hpp) dispatches alternating timestamped three-byte note-on/off packets every millisecond to an internal 24-note pattern and checks active state after another 20 ms. No physical MIDI or sound. The R13 stress model charges one successive measured sequential SF2 service time per FatFs request, including smaller metadata reads. The 420 waits total 471,328 µs with a 6,911 µs peak. Blocking delayed 51 events by at least 1 ms, worst 6,380 µs. Polling every 50 µs during waits reduced worst lag to 49 µs and missed zero. This clock models waits alone. SD data supplies the delays. The USB trial below measures actual USB storage waits separately. Physical MIDI transport jitter remains open.

## C on the powered hub

C ran at 125 MHz from SRAM. Times below begin at a request with USB already enumerated. They include descriptor checks, a new FAT mount, all six files, checksum work and unmount. The first HTML number is when the first 2 KiB of HTML are ready to send after the manifest. The total for S includes draining the last byte to UART. The host checks a complete snapshot before opening it. Enumeration from TinyUSB initialization to MSC mount took 1.507458 s in each measured session, outside these times. This was warm enumeration with the hub already powered.

| Request | First HTML (ms) | Complete (s) | MIDI events | ≥1 ms late |
|---|---:|---:|---:|---:|
| Original, local check (Q) | 15.945 | 1.256918 | 1,257 | 0 |
| Original, delivered to PC (S) | 52.828 | 70.566676 | 70,567 | 0 |
| Updated, local check (Q) | 16.025 | 1.258131 | 1,259 | 0 |
| Updated, delivered to PC (S) | 52.860 | 70.586586 | 70,587 | 0 |
| Fresh read-only host, updated (Q) | 15.976 | 1.258877 | 1,259 | 0 |
| Fresh read-only host, updated (S) | 52.737 | 70.586458 | 70,587 | 0 |

All six requests ended with zero held notes. The largest dispatch lag was **262 µs**. Each request made 431 MSC reads including FAT and metadata. The independent S transfer spent 909,610 µs in reads. Its median, p95, p99 and maximum read were 2,220, 2,268, 2,583 and 2,627 µs. The maximum over all six requests was 2,660 µs. The USB poll loop kept dispatching during those waits.

**Measured peak SRAM for the read-only trial was 71,952 bytes.** The RAM-only image spans 70,540 bytes through BSS, including code. Of that, 14,348 bytes from initialized data through BSS include a 2 KiB trace. The deepest observed stack use added 1,412 bytes. No linked heap allocation. The stack estimate counts from the top to the first changed byte in an 8 KiB 0xa5 fill checked via SWD before entry and after service. Untouched stack padding can escape detection. The temporary combined loader peaked at 200,980 bytes including its 98,304-byte staging buffer and a 1,532-byte stack high water. Neither number is the peak of an installed flash build. The embedded bundle alone exceeds C's SRAM. Its flash link and desktop measurements above supply the comparison.

Each Q follows the same service path with the serial payload discarded. S returns every byte. The physical transfer bottleneck is the probe UART. The original bundle would already take 70.45 s at nominal line rate with zero storage delay. The MIDI workload dispatches one 3-byte note event every millisecond in memory during the request. The final note is released before returning. No USB MIDI endpoint, physical notes or audio were used. This measures the elapsed time and dispatch jitter of each request, with no deadline claim for enumeration, updates or playback. There was one observation per row.

The [reader](bench.cpp) is built as a temporary no-flash program. The operator checked the permanent image, straps, UID and pin state, then loaded and read back C SRAM over SWD. A slot-specific UID guard and a watchdog protect the experiment. After an identity check (`?`), `Q` returns just the status and `S` returns the wire stream followed by status. Separate the status before using receive.py. `T` returns the last read trace in order, one little-endian 32-bit word per read. The high byte is the sector count and the low 24 bits are elapsed µs. No file data or addresses are retained in the trace. For a replay consume one [reads.csv](usb/reads.csv) row at a time for the chosen case, delaying by `us` per whole request. Each sector is 512 bytes. These delays exclude CRC, filesystem CPU work and serial transmission. Run `python3 usb_trace.py` offline to validate counts against [runs.csv](usb/runs.csv) and recover nearest-rank percentiles. All time fields there are µs, including lag and polling gap. Stack is bytes. Case new is the independent reader on v2. A q suffix selects the local check.

## Offline use

Run from labs/object-store/r34 on this Labs host with Node Playwright, Chromium, CMake, Ninja, Arm GCC, host GCC, Python 3 and PICO_SDK_PATH set.

```sh
bash run.sh
```

[run.sh](run.sh) prints a private output directory. Set STUDIO_DIR to the USB Descriptors build/studio directory if different (labs/usb-descriptors 8919e89, make studio-pack). TinyUSB dae3f9a is under Probe Hub build/tinyusb-next. Override with PICO_TINYUSB_PATH. The build reuses Probe Hub's workbench host fixes, R19's C-only discovery approach and Studio's already packed files. It does not use miniMIDI mod_config flash records. Run only offline. No upload or device command is part of the script. It also builds the read-only RAM reader, checks both response hashes, tests the memory-only loader with ASan and UBSan, and verifies the retained traces.

The tested updated kit on this checkout is local/miniMIDI, ignored by Git. Recreate it as snapshots/updated in the printed directory. [Updated hashes](updated-manifest.txt) cover every payload. The original START.HTM has SHA-256 ce01359a377d41ae6397b36abd4c3955333552055334593472dcdc625d543433. USB v2 adds a Quiet Lua example beside the editor. The offline browser test disables audio and device APIs, changes a draft, switches tabs, checks draft persistence, opens the linked APC page and verifies the new example against QUIET.LUA. It never simulates, connects, plays or executes the score.

[experiment.py](experiment.py) checks identical embedded and external v1 wire bytes. A new FAT16 image changes the page and manifest without a rebuild. The same executable reads v2, then v1 in fresh runs. It verifies the executable and target binary stayed unchanged. Missing image, damaged page and removal by closing the image after 40 reads each returned failure, discarded partial data and kept MIDI ticking. Truncated, extended and corrupted frames fail at the receiver. Host ASan/UBSan checks of healthy, corrupted and removed media passed. The sparse FAT test uses a non-PIE sanitizer executable after an intermittent sanitizer startup failure with PIE. No hot remount claim. USB detach invalidates the device session.

## How a computer receives Studio

C's native USB port is the **host** of the powered hub. The computer cannot directly mount its peripherals. Studio Zero is another downstream device with its own MSC. No changes were made to its drive. The tested bench route uses C UART0 through slot 3 of the separate debug probe to the computer. A single S request starts the read-only response. At 115200 baud 8N1, the 811,596-byte v1 transfer alone needs at least 70.45 s. The probe bridges UART to a separate USB serial connection.

[receive.py](receive.py) takes one complete captured response on stdin and a new destination directory. For example, with OUT set to the private build directory, run the file-backed transport without any hardware.

```sh
"$OUT/external" "$OUT/kit/2/disk.img" wall | python3 -B receive.py "$OUT/desk"
```

The computer opens desk/START.HTM locally. The six fixed files arrive in manifest order, manifest first. Each record is a little-endian 16-bit length and up to 2048 bytes. Zero ends a file with a little-endian CRC32. 65535 aborts the bundle with a length-prefixed fallback page. The receiver checks the whole manifest, lengths, CRCs and SHA-256 before renaming a staging directory. It only reports a static error on failure. The manifest checks consistency. It cannot authenticate the publisher. Use trusted kits. Publish no partial snapshot and keep one filesystem writer with readers detached during replacement.

With no computer the C host can read the powered hub locally and the modeled controller can dispatch MIDI events. The computer provides the browser and receives the download. The temporary service requires a serial request to start a transfer. The installed silent rig remains unchanged. No autonomous playback, power-disconnect test or simultaneous USB host/device operation was attempted.

## Identification and update

The original attempt stopped at [discovery](discovery.txt) when Studio Zero dropped out of the inventory. See the [first handback](handback.txt). After separate Zero maintenance Jill assigned a new exclusive silent session. The new [baseline](usb/before.txt) had Studio back and the APC absent. The headset, Studio, two hubs and their descriptors matched the earlier USB Descriptors R19 inventory. The additional device was **8644:800b** on port 3 of C's root 0bda:5411 hub. Studio's cafe:4052 MSC interface 7 is on the nested hub, port 4. The temporary host skipped every downstream port except root port 3. Addresses in the filtered host differ from those in the installed workbench.

Read-only checks before provisioning confirmed configuration SHA-256 `da44a0199d46992a584300ce3053ea253b0db2b7b8edb33566039a05fb7a0ed8`, MSC interface 0 (08/06/50), only LUN 0, USB Flash Disk revision 0100, serial fingerprint 0f5357ea, 3,915,776 sectors of 512 bytes. FAT16 b470241c starts at 32 with 64 sectors per cluster. The two 239-sector FATs agreed, the clean flags were set and 46,009 clusters were free. No existing miniMIDI entry. [Device checks and write counts](usb/provision.txt) omit unrelated filenames and contents.

A temporary C loader used FatFs to create miniMIDI and the six files with exclusive creation. The computer staged chunks in C SRAM via slot 3 SWD, verified each stage and checked the complete v1 response against the original before permitting v2. Each piece was bound to its file, offset, length and CRC32. Only the changed first and last chunks of START.HTM and the new manifest were sent in the update. No disk format or deletion. There are now 45,979 free clusters. All files were closed and the filesystem unmounted between updates and reads. The update runs in place. Readers must stay out until the new manifest verifies. A power interruption can leave an inconsistent kit which the receiver rejects.

SYNCHRONIZE CACHE(10) returned 05/24/00 again. MODE SENSE(6) returned a header without a cache page, and one immediate readiness check failed. A fresh session passed two TEST UNIT READY and read checks before provisioning. All 229 original and 26 update WRITE(10) commands waited for completion and matching READ(10) bytes, including directory and FAT writes. The loader's CTRL_SYNC required verified counts and TEST UNIT READY. This checks host completion and readability. It cannot certify persistence in a controller cache through power loss.

The first on-board stack scanner faulted at 0x20041000 after writing and closing v1. C returned to silent flash through a watchdog reset. A read-only reproduction located the failing byte load at PC 0x20001070. The corrected test measured the painted region externally via SWD after the requests. Both v1 and v2 were served by the **same uninterrupted corrected SRAM image**. A separate read-only image checked the final kit. The maintenance loader and its staging space are excluded from the two flash links. The [memory-only rehearsal](rehearsal/sim.cpp) exercises the fixed write sequence on synthetic sectors. It checks untouched sentinel data, collision rejection, damaged staging, FAT mirrors and both complete versions. Its simulated allocation pattern differs from the real drive.

## Release

[Bench released at 10:17:17 UTC, December 20](usb/handback.txt). The A/B/C flash spans, UIDs, running tags, advancing heartbeats, GP18–20 and PIO checks passed. Probe E6625887D3712437 was idle at epoch 2163 with SWD deselected and all bridges off. C's USB node table matched the starting bytes, including Studio and the disposable drive. **The APC was missing before and after**. During some C restarts, a temporary SWD breakpoint retired the stalled 0x7408 EP0 buffer only on hub 7 port 4 with the transfer engine idle. The breakpoints were removed. The installed C image may encounter this again on a future reset. UART3 errors rose from 6 to 8, including the failed probe session. No overflow increase. Both delivered kits and the fresh reread verified independently, so the exact cause of the counter changes remains open.

The rig was kept as wired. No amp, microphone, USB audio stream, playback, SD, user library or RP2350 access. Only the identified USB flash drive was written in the resumed round. No installed image changes. No service left running.
