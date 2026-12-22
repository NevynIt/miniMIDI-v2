# PiZero SD sampler · R139

[Play the comparisons](https://ai.dweomyr.it/minimidi/mmedia/#r139) · [Measured limits by score](measured.md) · [Every run](runs.txt) · [Prepare timings](prepare.txt)

## Which preset to use

Start with **Dense at two voices** for full-rate stereo, or **Small at three** when slower reads matter more than stereo width. These are conservative choices for this PiZero and card. Alpha needs its own measurements.

| Simultaneous score | 16 KiB clean / first miss | 128 KiB clean / first miss |
| --- | ---: | ---: |
| Tide PCM24 | 1 / 2 | 1 / 2 |
| Straight PCM16 | 1 / 2 | 2 / 3 |
| Octaves PCM16 | 1 / 2 | 2 / 3 |
| Dense PCM16 | 1 / 2 | 4 / 5 |
| Small mono | 2 / 3 | 5 / 6 |
| Resident Loop | 5 / 6 | 5 / 6 |

The clean limit here requires three full passes. Tide and Straight ran out of sample data first. Octaves at three notes passed once and starved twice during 30 ms refill delays. Its staggered score reached four clean notes. Dense sustained four simultaneous cursors over three files, with 1,821,084 B read after note-on, 2.87 ms refill p95 and 9.39 ms worst refill. Five notes both missed a deadline and starved. The first three keys use the same samples in Dense and Octaves. The difference between these trials does not establish a general advantage for finer pitch spacing. Cache distribution and card stalls matter.

Small held five notes, four moving beyond their pinned starts. The sixth attack missed the first deadline even though the digital mix matched. Loop held five entirely in memory and hit the same timing limit. Lower keys sharing one region let the original reach four notes, while a prolonged slow period interrupted even one original note in one of the staggered trials. No single result is a guaranteed voice count.

With 73 ms between attacks, Small reached the eight-voice software cap in all three trials. Five voices streamed beyond their starts. The longest refill was 39.112 ms. Eight is a lower bound for that pattern. In the ten-key split test, Tide starved in 370 blocks and Straight in 140. Octaves, Dense, Small and Loop matched their references without a missed block. Octaves read just 248,832 B after note-on compared with 811,008 B for Straight in that test.

### Live USB MIDI cross-check

The host sent the same opening chord at velocity 32 in one RawMIDI write, pedal down at about 300 ms, note-offs at about 2,490 ms, then pedal up at about 3,210 ms. Each trial reloaded the preset. The [12 live checks](midi.txt) count all attacks, note-offs, peak voices, final silence and timing faults. Host scheduling prevents a sample-exact comparison. The browser plays the corresponding generated score.

| Preset | Live notes | Passed | Worst refill |
| --- | ---: | ---: | ---: |
| Dense | 2 | 3/3 | 8.339 ms |
| Dense | 4 | 2/3 | 31.954 ms |
| Small | 3 | 3/3 | 37.979 ms |
| Loop | 5 | 3/3 | Resident |

The failed live four-note Dense run reported 1,763 starved blocks. Every key released. This is the reason to keep margin below the four-note timed result. The Alpha USB comparison was still pending at handoff.

## First note

On the assigned Waveshare RP2040-PiZero with the verified card, keep the USB serial terminal connected at 115200 with LF line endings. Use the same cable for USB MIDI.

1. Send `id` and check for `build=Play139`. Send `open` once. Wait about five seconds for `ok=1 protected=1`. The board checks the original and the complete generated bank before enabling it.
2. Send `play 3`. Wait for `ok=1`. Play C4 (MIDI 60, velocity 72) on the PiZero MIDI output from a controller or DAW. Add C5. Send `meter` while holding, then after release. Expect a nonzero digital peak and finally `held=0 active=0`.
3. Switch with MIDI Program Change (zero-based numbers below). Pedal is CC64. CC120 or CC123 clears the whole stage. A change cuts the previous program and loads new attacks. Wait for the new program before performing. Use one MIDI channel. Send `off` to detach, then `clear` to clear the built-in voice. The card session also expires after two minutes of inactivity or a serial disconnect.

The USB interfaces carry MIDI and serial. There is **no USB audio, DAC or speaker output**. MIDI triggers real 48 kHz stereo blocks in RAM. The page renders the clean digital reference locally. It cannot reproduce a particular card stall.

| Program | Material |
| --- | --- |
| 0 | Tide, generated stereo PCM24 at 48 kHz |
| 1 | Straight, same rate and channels, upper 16 bits |
| 2 | Octaves, stereo PCM16 roots 60, 72 and 84 |
| 3 | Dense, adds roots 66 and 78 |
| 4 | Loop, resident mono sustain from the 12 kHz base |
| 5 | Small, mono at 12 kHz with the three Octaves roots |
| 6, 7, 8 | After `scan`, the first parseable SoundFont program, loose Decent Sampler preset and WAV respectively. Use the returned `key` and `velocity` |

The on-board scan tries program zero and up to 32 candidates per type, with a 50,000-step cap. It uses the R134 compact subset. The loose WAV plays via an in-memory one-region mapping. Private paths never enter the serial protocol. This experiment requires the matched bank to open the SD session. With SD closed, MIDI uses the built-in Reed137 finite voice. The fallback renders 12,000 mono frames on demand.

## What ran

The same standalone RP2040 at 125 MHz read its own microSD via SPI0 at 20.833 MHz. The R137 recovery path and R138 pins remain unchanged. Only digital output was measured. On the final image, USB RawMIDI sent a 90 ms strike, a 1.33 s hold with pedal and key-up, then a separate note and CC120 for each of the nine selections. All sounded digitally. Every post-release and panic check had zero active and held voices. The real library SoundFont and Decent Sampler preset both streamed beyond their preloads. We waited for the preset's declared release. A separate loose WAV initially starved because the alias forced two metadata lookups per refill. Binding the same checked handle for the mount epoch cleared the fault. All nine completed with zero starvation and zero late blocks. A Program Change from Octaves to Small while a key was held cleared the old voice. A new C5 sounded and CC123 cleared it. No library content or identifying metadata is published.

The built-in fallback matched independent integer renders sample for sample at keys 62, 69 and 62 (velocities 72, 108 and 72). Note-offs and CC120 zeroed the captured buffers. The matched trials used the board clock and pinned MIDI events, separately from this live USB input test.

## Prepare on the PiZero

R137 `554af8265ca5`, R138 `e39b2fb44d33` and R142 `274649dc384f` supply the USB recovery, file service, [generator and map](../r142/BOARDS.md), [score](../r142/score.hpp), [file checksums](../r142/crc.txt) and [PCM references](../r142/vectors.txt). No host-produced files were copied to the card.

The measured one-shot build is at `3d151ad`. The stage build takes the same target header and an operator-supplied authorization header binding the full UID, CID fingerprint, capacity, volume, free count and the private one-use command. Only build it with a fresh grant and audited empty destination via `bash r139/build.sh "$out/player" stage`. Only the explicitly authorized session had the guarded Save139 image. With playback stopped, send `preview`. It verifies board, card, Tide, filesystem geometry, clean flags, both FATs, free space and an unused directory slot. It shows keys 36–90, the five roots, 13 files, 3,182,183 bytes and 3,391,488 bytes of allocation. Then send `Prepare Tide <one-time grant>` once on the same connection. Read progress until the final BANK response. A serial byte cancels the job. A cancelled or failed write must be inspected and never resumed. Normal boot, browsing and playing never initiate conversion.

Only the new directory, its declared create-new files and the FAT and free-space changes for those 207 previously free clusters are permitted. The separate R138 save gate is unchanged. The sample data precede the presets. The converter reads the original in eight passes, using 2 KiB input and output buffers and retained filter histories. The board closed and synced, revoked the grant, restarted the card, remounted read-only and compared each file's size and CRC32 with the pin. The original source pair and both FAT copies passed again. A repeated `open` uses that verified bank. Incomplete sets are refused.

| On-board step | Result |
| --- | ---: |
| Source bytes read during conversion | 12,582,912 |
| File bytes added | 3,182,183 |
| Original plus bank | 4,755,739 |
| Prepare through sync | 61.156545 s |
| Protected reopen and full verification | 4.502864 s |
| Separate post-write FAT audit | 15.219389 s |
| Progress updates / longest service gap | 62 / 1.585 ms |
| Stack high water through conversion and audit | 1,700 B |

## Linked cost

Flash spans the binary including initializers. Static RAM spans the vector table to the end of BSS, including RAM-resident code. The SDK reserves an additional 16,384 bytes for the main stack. High-water marks use painted stacks. The second core's 8,192-byte stack is already in static RAM in the last two builds.

| RP2040 image | Flash B | Static RAM B |
| --- | ---: | ---: |
| Original single-core player, read-only | 102,404 | 224,868 |
| Same with guarded Prepare, actually used | 121,900 | 233,288 |
| Increment during the physical conversion | 19,496 | 8,420 |
| Installed two-core Play139, read-only | 109,052 | 241,952 |
| Same with guarded Prepare, link check only | 128,556 | 250,356 |
| Increment on the final player | 19,504 | 8,404 |

The physical Prepare build used 234,988 B including the observed stack. Play139 reached 1,888 B main stack and 604 B worker stack in the timed trials. Replacing the worker reservation with its observed use gives 236,252 B of RAM including the two stack high-water marks. With both stack reservations the player occupies 258,336 B. Both builds already need the 5,864 B Card object, including 5,716 B of work space for conversion or verification. The one-shot guard adds 8,264 B. The read-only player pays no filesystem writer cost. In the [isolated RP2040 link comparison](../r142/links.txt), the filesystem writer adds 4,336 B flash and 64 B static RAM. The matched converter then adds 13,364 B and 5,864 B. Those isolated increments should not be added again to the full-image numbers.

## Reading the trials

Use `open` then `score 3 0 4 64 16` to run Dense's four-note chord. Arguments are program, pattern, note count, total pages and rolling pages. The score starts after preload. Each page holds 2,048 bytes. Use `8 5` for the stock R134 compact allocation and `64 16` for the tuned allocation. The physical arena is sized for 64 pages in both cases. R134 can move more pages into the pinned start when the entire playable sample fits. The CSV-like [table](runs.txt) is space-delimited.

- Patterns 0 and 1 use keys 60, 72, 84, 55, 67, 79, 63 and 77 together or 73 ms apart. Pattern 2 adds keys 48–55 in one region. Pattern 3 uses ten note events crossing splits. Its command uses a placeholder count of 1. Each score includes sustain, key-ups, pedal-up and a final Panic. The voice cap is eight.
- A clean run needs 4,000 scheduled 1 ms blocks, 192,000 stereo frames, all expected attacks and peak voices, no drop, steal, clipping, missing audio, silent active block or late completion, no stuck note and an exact PCM16LE interleaved CRC32 match. A note that reached the sample end before key-up has no envelope left to release. The reference checks the full tails. The bracket escalates one note at a time and repeats the last clean and first failing case at least three times. A single failure disqualifies a count from the repeatable range.
- `peak` counts voices. Each generated note has one layer. `files` counts source files at peak concurrency. `cursors` counts simultaneous voices beyond their pinned starts. Voices sharing a region can consume a single cached page. `resident` counts fully pinned zones. `reads` and `bytes` count completed page transfers after note-on. `sectors` counts SD sectors including filesystem work.
- Times are microseconds except `ms`, `firstMiss` and `firstLate` (1-based milliseconds, zero when absent). `p95` uses nearest rank. `worst` includes the delay until delivery on the mixer core. `sector` is the maximum one-sector read. `starve` counts affected 64-frame R12 blocks. `late` counts 48-frame callbacks completed beyond their deadlines. `render` includes MIDI events, mixing and checksum. `schedule` adds request selection. `io` includes blocking waits on the second core. These are measured work times, excluding polling and background USB service. `stack` and `worker` are cumulative stack high-water bytes.
- The player retains R12 arithmetic and R14 alignment. It caches the exact pitch calculation for a zone covering each key. Critical mixing code runs in SRAM. Core 1 reads a single outstanding page, then hands it to core 0. Tuned playback keeps up to five file handles and limits look-ahead to six pages. No sample data lives in firmware flash.

## Reproduce offline

Use the lab checkout with the pinned Git objects, Pico SDK 2.1.1 (bddd20f), ARM GCC 12.2.1 and Emscripten. From labs/mmedia, for a build check with a synthetic folder suffix:

    out=$(mktemp -d)
    mkdir "$out/player"
    printf '#define BANK_ID 2\n#define BANK_DIR "M1420002"\n' >"$out/player/target.h"
    bash r139/build.sh "$out/player" read
    bash r142/board.sh "$out/model"
    bash r139/check.sh "$out/player" "$out/model"
    bash r139/wasm.sh >"$out/reference.js"
    cmp "$out/reference.js" r139/reference.js
    node r139/check.mjs
    python3 r139/results.py

For a matching player build, use the four hexadecimal digits of the verified generated folder as BANK_ID and the full eight-character generated folder name as BANK_DIR in target.h. The build directory must stay outside the lab. The example uses a disposable FAT image. The host checks cover short writes, cancellation, interruption, duplicate rejection, all 13 files, both original files and all 150 reference renders. The browser generates the same samples in memory on demand. A bad reference hash is rejected. To regenerate the measurement table, pass line-delimited JSON files of numeric PLAY fields from the matched bank to results.py, then run it again without arguments.

The installed Play139 UF2 has SHA-256 `1d119711ea2bb7383ac3b6c92bd29dd110da568fbf363944b27f18163cf0d9f3`. All 426 RP2040 blocks passed inspection. The read-only image omits disk writes, directory creation, file writes and SD programming. The guarded image and its board, card and authorization bindings remain private. Under a new reservation use only the assigned physical port, verify the full running ID, send `bootsel` with LF, verify the flash ID in ROM at that same port and target only that address. The 2.5 s watchdog retains USB recovery. The physical handoff passed normal reboot, serial BOOTSEL, full flash identity, verification against the UF2 and 20 post-reboot pings. Both USB clients closed with the card detached, SD pins released and no voice activity.
