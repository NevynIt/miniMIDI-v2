# R103 · NIGHT 8 from Alpha’s USB host

**USB passed on the wired R9 panel.** Jill removed the SD card and authorized a new run on the black hub. Alpha found three SoundFonts, read actual sample data and then loaded R98 from the new folder `miniMIDI/NIGHT8/`. Four independent SRAM starts produced the reference Halo PCM. [The earlier SD attempt remains on hold.](SD.md) Keep GP10–13 and GP18–21 released.

[Measured UART results](results/usb.txt) · [Reader for APC Live](preload.hpp) · [Fault cases, show and link budgets](../usb-bank/README.md)

## Choice for the show

Use **HALO_ONLY** while stopped. Drums and Reed stay in flash. Playing then makes no disk requests. Loading all ten sounds costs another 53,488 bytes of SRAM. The combined APC Live link leaves 87,768 bytes before dynamic allocations for Halo or 34,280 for full. Each fetch of 2 KiB takes about 34 music blocks at 48 frames per millisecond. Never wait for the stick in a render callback.

| Physical profile | From host start, µs | After selection, µs | READ(10) / sectors / 2 KiB requests | Worst read, µs | Reader with timers, B |
|---|---:|---:|---:|---:|---:|
| Halo 1 | 3,163,605 | 313,479 | 18 / 33 / 5 | 33,991 | 14,024 |
| Halo 2 | 3,149,601 | 313,474 | 18 / 33 / 5 | 33,992 | 14,024 |
| Full 1 | 4,116,154 | 1,280,026 | 45 / 139 / 31 | 33,992 | 67,512 |
| Full 2 | 4,116,154 | 1,280,028 | 45 / 139 / 31 | 33,998 | 67,512 |

Cold program starts on an already powered hub. The first interval includes host initialization, enumeration, identity checks and loading. The second runs from the load call through read-only unmount including validation. Both exclude the later render. One earlier attempt to discover the hub for staging timed out after five seconds with zero configurations. No writer opened. The next fresh start checked identity from scratch and succeeded. Retain the flash fallback.

The [proof](hub/prove.hpp) binds only the validated external bank to R99. Neither reader embeds sample data or links a writer. On each run key 72 at velocity 127, ID 9, produced 5,568 PCM16LE frames at 24 kHz (CRC32 `02e54042`) and 11,136 at 48 kHz (`4ba09cca`). The 48 kHz result had 11,078 nonzero frames, peak 8,960, worst isolated 48-frame block 98 µs, zero additional reads and zero after Panic. This is the sample attack. Delta’s Halo104 app stayed separate.

No APC was present. The USB sound card stayed idle. Simultaneous physical MIDI, lamps and sound-card traffic remain unmeasured. At 120 MHz there is no evidence yet for the whole 1 ms mix deadline. R105 remains installed with its original flash bank. The USB loader ran in temporary SRAM only.

## Single-host integration

1. Reuse the R96/R131 full-speed host on Alpha GP16 D+ and GP17 D− at 120 MHz, PIO0 SM0–2 and DMA7. Keep the VIA hub descriptor fix from [CMakeLists.txt](hub/CMakeLists.txt). Enable TinyUSB host MSC. Keep one owner of TinyUSB, FatFs drive 0, the MSC unmount callback and disk functions.
2. Include [preload.hpp](preload.hpp) once, alongside R98 `mmb1.hpp`, TinyUSB and the read-only FatFs configuration from [pack.py](../usb-bank/pack.py). Define `HALO_ONLY` before inclusion for the smaller bank. Optional `R103_READ_TIMING` requires `time_us_32()`. [panel.cpp](hub/panel.cpp) and [prove.hpp](hub/prove.hpp) show the tested inventory gate. Require a live match of path, configuration, single LUN, geometry and serial fingerprint. Reject ambiguity. Never reuse an address across detach.
3. Give discovery its own deadline. Once muted and outside callbacks, call `usb_bank::boot.load(approved_daddr, poll, monotonic_ms)` once. The service callback must pump the shared USB host, device and watchdog without blocking. Inhibit transport and discard stale boot gestures. A 2,000 ms total deadline starts after selection. Each request is capped at 250 ms, up to 192 requests. The poll loop must return for deadlines to be checked.
4. Bind after player initialization with `panel.m.attacks.bind(usb_bank::boot.published(), player.bank ? &player.flash : nullptr)`. The first pointer stays null unless the index, length, MMB1 structure, CRC, IDs and Halo metadata all pass and the volume closes. Read `result`, `verifiedCRC()`, `elapsed` and `longest` (ms), `reads` and `sectors`. A failure or removal before publication keeps flash. No restart of the reader within the session. A late transfer can reach only the static packet buffer. Keep the arena alive after unmount for all sounding voices.

The [offline run](../usb-bank/simulation.txt) exercised both profiles on fragmented FAT16, FAT32 and exFAT, a 180 ms stall, missing and wrong drives, missing index, truncation, corruption, short data, bad tag, detach, late completion and total timeout. During transfer the model serviced MIDI and lamps. After simulated removal, the eight-bar Halo show used 109 flash strikes and four external hits, changing only bar three. Both profiles and flash alone had two attack voice steals, no dropped events and no held notes at the end.

## USB inventory and staging

R131 at fc39c392808d identified hub 2109:2822, port 1 stick 8644:800b, port 2 sound card 001f:0b21 and port 3 Bravo. Interface 0 was MSC 08/06/50, bulk 82/01, 64 bytes. One LUN held 3,915,776 sectors of 512 bytes (2,004,877,312 bytes). Device and volume fingerprints matched R34. Sector zero matched twice. FAT16 started at LBA 32 with 32 KiB clusters. Both 239-sector FATs agreed and the clean flags were set before and after staging.

[The bounded scan](hub/inspect.hpp) stopped at three SoundFonts. It reread each 2 KiB header and another 2 KiB inside LIST sdta/smpl twice. All pairs matched. The six sample reads took 33,985–33,997 µs. The 130,002 µs maximum in the scan includes 8 KiB FAT mirror requests. This establishes sample access only. No library index, filenames or personal audio left the board.

[The one-shot writer](hub/stage.hpp) required the original geometry, mirrors, free count, existing miniMIDI parent and an unused NIGHT8 name. Only newly allocated space, its FAT links and one unused parent entry could change. No erase, overwrite or format. It used create-new, sync, close and byte plus CRC verification per file. The index came last. The old files were left in place. Free space went from 202,240 to 202,048 KiB.

| Publication order in miniMIDI/NIGHT8 | Bytes | CRC32 |
|---|---:|---|
| BANK.BIN | 64,648 | bf5ab681 |
| HALO.BIN | 11,164 | 788c0307 |
| LICENSE.TXT | 1,064 | 1b3cf4be |
| INDEX.TXT | 100 | a5bdd440 |

All 108 write requests passed immediate block readback. Five syncs completed. All four files matched again after a write-protected remount. Sync checks readback and TEST UNIT READY. The device previously rejected SYNCHRONIZE CACHE in R34. Sudden power loss durability is unproven.

## Reproduce offline

Use the shared clone, Pico SDK 2.1.1 at /opt/pico-sdk, Arm GCC 12, CMake, Ninja, GNU C++ and the local Probe Hub Git caches. The scripts pin R131 fc39c392808d, R98 afd6c8664313, R99 player from 64061fdd9210, TinyUSB dae3f9a and Pico-PIO-USB b186e36. From labs/object-store/r103/hub the following commands only build and test in a disposable directory.

```sh
out=$(mktemp -d)
for profile in scan stage full halo
do
  bash build.sh "$out" "$profile"
done
bash rehearse.sh "$out"
sha256sum "$out/NIGHT8-USB.zip"
```

All four SRAM images rebuilt with the SHA-256 values in [results](results/usb.txt). The stage image is specific to the pre-stage state and cannot be reused on this populated folder. No device tools run here. The six sanitizer cases cover success, name collision, mirror damage, wrong identity, interrupted write and wrong configuration on synthetic sectors. For the 28 loader cases and combined link comparison follow [the simulation instructions](../usb-bank/README.md).

## Release on 21 December 2026 at 23:58:16 UTC

Verified Alpha 5-1, Charlie 3-1, Probe Hub 7-1 and slot identities against R131. The directed flash check matched R105 `d36c614cc7a43cdfb33454f2ccfc689615622f42d2247d18ee897e6e2878f2a7`. After the final SRAM boot Alpha returned to R105 in Panic, playing, gates, voices, host, speaker, audio OE, USB streams and SD all zero. P1 and P4 R95net returned 20/20 each. P3 reported Halo104 in app mode. No Delta update, probe change, microphone, capture or physical audio. P2 and P3 cumulative UART error counters ended at 1 and 3, no overflows. All clients closed, four bridges off, SWD deselected, OE, pulls and queue clear. Panel and probe released.
