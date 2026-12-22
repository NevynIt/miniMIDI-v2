# R121 · Take Night Keys home

[Inspect the two copies and hear the edit](https://ai.dweomyr.it/minimidi/object-store/#drives) · [Download R115](https://ai.dweomyr.it/minimidi/mmedia/R115.zip) · [Build and delivery hashes](results/SHA256.txt)

**One native Alpha identity delivered two read-only logical disks while Bravo played MIDI.** The PC recovered every byte of the 15,194,857-byte R115 kit through the synthetic disk. A separate curated disk supplied the real R103 bank. The stick stayed private. The panel has no SD card. R95 and the early [R103 check](../r103/SD.md) found no usable CMD0 response. Whole-card delivery, SD staging and local/PC SD coherence remain unmeasured.

## Play without a board

Unzip the full kit. Keep all ten files together. Open `miniMIDI/R115-01/START.HTM` and look for **N8-C5 · 115.01**. Choose Browser, enable sound and play D4–F4–A4, then A4, F4 and C5. Set Attack to 127 and Release to 0. Play again, compare Alpha simulation and save the two settings. MMEDIA.HTM opens the editor and APC.HTM opens the pad simulator. These run from local files offline. The lab page offers both settings in its preview menu. The smaller Night keys ZIP on that page holds the independent flash synth.

## What crossed each cable

Alpha RP2350B ran at 144 MHz. Its native PC cable carried CDC and one MSC interface with GET_MAX_LUN 1. GP16/17 hosted the VIA black hub. We found the verified stick on port 1, an idle audio device on 2 and R102B Bravo on 3. No physical APC appeared. SD GP10–13 and local audio GP18–21 stayed inputs. No sound or microphone path ran.

| LUN | Name | Origin and contents |
|---|---|---|
| 0 on both builds | MMLAUNCH | R114 embedded flash image, 768 FAT12 sectors. The SRAM test linked the same 11,932-byte launcher data. It made no change to physical flash. |
| 1 on sim | SIMSTUDIO | Generated 16 MiB FAT16 volume. Full R115 from mMedia 3f43acb258aa. The PC supplied 16 KiB pages over serial on demand, each verified against a compiled SHA-256. Alpha returned sectors over MSC. This measures a round trip and requires the backing client. |
| 1 on curated | NIGHTUSB | Fresh 16 MiB FAT16 view. R115 START.HTM, license and credits from the SRAM image. Only BANK.BIN comes from the stick. The standalone START page embeds the same Reed sample. Links to the three sibling apps require the full kit. |

Only one profile runs at a time. Both start with unit 0 available and unit 1 reporting no medium. In the measured client both require the verified hub and bank before enabling unit 1. NIGHTUSB needs no PC page service. Both temporary builds return to the installed player on reboot or session expiry. Unplugging the computer takes away the computer UI. A previously copied studio keeps working on the computer.

The native client claimed just the temporary Alpha mass-storage interface through Linux usbfs. It sent real SCSI commands to both units, read back every sector, compared whole-image SHA-256 and used [read-only FatFs](extract.c) on these returned bytes. Chromium then opened the extracted files with networking disabled. Direct OS drive-letter mounts and arbitrary desktop automounters remain untested.

## Integrity and MIDI

[Stick binding](../r140/drive.hpp) checks the hub path, VID/PID, MSC configuration, serial fingerprint, LUN, capacity and sector size. [Reader](serve.hpp) checks FAT geometry, volume ID, exact fixed path and 64,648-byte length. Each 2 KiB page must match a compiled digest before export, including zero padding on the last page. Alpha checks the whole bank before service and again afterwards. The curated mapping contains only new metadata, approved files and zero fill. No host LBA or filename ever selects a raw stick sector. No filesystem writer or USB host WRITE(10) linked. These checks cover the source bank, without scanning or hashing unrelated contents.

Both units reported write protection. Each ejected and reloaded while the other remained readable. A disposable SIMSTUDIO WRITE(10) failed with DATA PROTECT 07/27. On both builds one injected failed read returned MEDIUM ERROR 03/11. The retry matched. This fault was in the virtual reader. The real stick stayed attached. An uncertain host transfer latches failure and requires fresh identification. The initial discovery attempt saw zero configurations and kept LUN 1 unavailable. A fresh directed SRAM start recovered without rewiring.

| Test | Complete copy | p50 / p95 / p99 / max per 16 KiB, ms | MIDI replies | Longest MIDI round trip |
|---|---:|---|---:|---:|
| [NIGHTUSB](results/curated.txt) | 17.782 s | 17.043 / 17.629 / 17.908 / 67.321 | 192/192 during bank reads | 2.338 ms |
| [SIMSTUDIO](results/sim.txt) | 48.534 s | 47.317 / 48.004 / 48.300 / 48.610 | 384/384 during copy | 2.033 ms |
| [SIMSTUDIO repeat](results/rearmed.txt) | 49.324 s | 48.051 / 48.697 / 48.973 / 49.327 | 384/384 during copy | 2.024 ms |
| Reopened studio, two envelope changes and Alpha take | — | Browser checks completed while Bravo was running | 384/384 | 15.528 ms |

The 16 MiB images include unused sectors. The curated copy reads most bytes from SRAM. Its MIDI stress test ran separately, repeating the full bank extent 13 times in 3.437 s, with real PIO host reads, native MSC traffic and interleaved launcher checks. Bravo played eight bars at 5×. SIMSTUDIO used 16 bars at 1× during the first 32 s of each copy. No sustained audio deadline was tested. The browser pass had a substantially longer worst MIDI reply. Keep this transfer mode out of a latency-critical performance until that tail is understood.

[First curated trace](results/nightusb-us.txt) · [Synthetic](results/simstudio-us.txt) · [Repeat](results/repeat-us.txt). Each line gives host wall time in microseconds for one 32-sector READ(10), including host scheduling. Zero-based line i starts at LBA 32i. Append the next 16 KiB after delaying by that line’s value. The complete copy also includes interleaved LUN 0 checks and comparisons. The chart uses the first two traces. The separate device maxus field measures foreground sector preparation. Bank overlap counts reads after the first MIDI event while the receiver is armed, including later reads after the song ends.

**Repeat-take fix.** [The first attempt at a second take](results/before-rearm.txt) returned 384 replies with the wrong sequence. Bravo cleared its index while Alpha continued at 384. The final sim build rearms Alpha between takes after checking releases and errors. The next two takes passed consecutively, ending with no held notes, pedal, pads, misses or timeouts.

## Digital comparison

[Offline Chromium report](results/browser.json) · [During Bravo MIDI](results/browser-midi.json). The direct file test covered 75 editor tiles, a Reed Drive change, both bank auditions, APC pad velocities 32/64/96/127 and mute to zero. The separate full rehearsal counted 109 flash strikes. Chromium had its audio devices disabled and the Web Audio destination disconnected. The MIDI picker used a fixture. The explicit test command sent the saved envelope values over CDC to real Alpha, which generated the same 14 R115 messages at exact score frames and ran R101's digital engine into memory. No real Web MIDI connection, physical speaker output or timed audio stream is claimed.

| Attack / Release | Browser mono PCM16LE CRC32 | Alpha stereo PCM16LE CRC32 |
|---|---|---|
| 5 / 38 | df012e12 | 8626e3cc / 58859586 |
| 127 / 0 | 4202e0c8 | 797cefe1 / 707ad319 |

Each take has 96,000 frames per channel at 48 kHz. Browser interpolates the original Reed. Alpha mixes its flash attack with synthesis. Both hardware channel checks matched R115’s simulation on both takes, with six strikes and zero drops each.

## Reproduce

Use the shared clone, Pico SDK, Arm GCC, R112 vendor archive, Probe Hub caches, Node 22, Playwright Chromium and mMedia’s installed dependencies. From this directory the following commands are offline. Use the checked ZIP named in R115 history.

```sh
out=$(mktemp -d)
kit=/tmp/minimidi-r115-mmedia/R115.zip
bash build.sh "$out" "$kit"
python3 -B verify.py "$out/audit"
mkdir "$out/replay"
cp "$out/audit/drive_image.img" "$out/replay/MMLAUNCH.img"
cp "$out/audit/SIMSTUDIO.img" "$out/replay/"
bash browser.sh "$out/audit" "$out/replay" "$kit"
```

[Build](build.sh) reuses R140’s R112 e8289ff0df80 host selection, Adafruit 39947983 ordinary IN bursts, VIA fix, TinyUSB dae3f9a with exact transfer checks and R114 reset and sense handling. No ISO hook. Linked text + data + BSS were 438,996 bytes for final sim and 484,552 for curated. These figures exclude stack headroom. The first sim build before rearm had UF2 SHA-256 `b5528a99ce63c6bef1f2bd0a7bb55999e0c26a8c9acda2ff2949f717b23045bb`.

Only under a fresh assigned panel window, repeat the current BENCH and R9 checks. Verify the exact Alpha path and UID in firmware and ROM before an individually directed no-flash load. The [operator entry point](operator121.py) packages the tested [copy](copy121.py) and [second take](live.py) for an already running approved SRAM build. It checks the current R121_CLAIM, requires a fresh results directory and leaves the ROM transition to the assigned operator. Use `python3 -B operator121.py "$out/audit" sim "$out/test" --browser "$kit"` for both takes, omit the browser option for the factory take or use `curated` alone for the bank. Verify installed idle after return. The packaged entry point was checked offline, with the physical runs driven by the local R140 operator wrapper.

**Released 22 December 2026 at 03:47:21 UTC.** Both units ejected, reader closed. Only Alpha at 5-1 used targeted SRAM loads. R133A rev3 at 144 MHz returned muted, host off, alt zero, no tail, SD and audio enables clear. Bravo R102B stopped and cleared. Probe 7-1 idle, bridges off, SWD deselected and outputs clear. Charlie at 3-1, Delta, the probe firmware, installed player and all media were preserved.
