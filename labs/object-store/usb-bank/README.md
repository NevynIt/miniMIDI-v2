# NIGHT 8 from a USB stick

**Preload Halo once, while stopped.** Keep the drums and Reed in internal flash. In the native eight-bar show with a simulated Delta, this adds four Halo attacks to the existing 109 flash strikes. Only bar three changes. A full bank also works in the model and replaces the other attacks. Both runs continue from SRAM after removing the drive. The two profiles use a single USB host. Neither needs PSRAM.

This is an offline option for the black hub. The installed R105 does not contain this loader. No physical SD access, sound output or hardware commands are part of these scripts. The USB sound card is enumerated and idle in the model. The link study produces comparison ELFs only for the combined profiles. Do not deploy them.

## The USB kit

The ZIP has a single folder under `miniMIDI/NIGHT8/`. [pack.py](pack.py) checks mMedia's MIT R98 release, extracts the original ID 9 into a smaller MMB1 file with the same samples and creates INDEX.TXT last. All lengths are in bytes. Use an unused directory, preserve other files and avoid concurrent writers. The reader accepts the exact kit only. A copy of unrelated WAVs or a sound library will need an importer.

| File | Bytes | CRC32 |
|---|---:|---|
| BANK.BIN | 64,648 | bf5ab681 |
| HALO.BIN | 11,164 | 788c0307 |
| LICENSE.TXT | 1,064 | 1b3cf4be |

## How to integrate

1. On core 0 start the single R96 host. Service USB during discovery and preload. In a real build use the approved drive's current inventory, mount session and path. The offline selector accepts only the fictitious f00d:103b on model port 4. The separate [R103 hardware test](../r103/README.md) verified the physical stick on port 1. Only one 512-byte-sector LUN is accepted.
2. Use [reader.hpp](reader.hpp) in one translation unit, the shared [preload.hpp](../r103/preload.hpp), R98 mmb1.hpp and host MSC. The selected profile is fixed at link time. Define HALO_ONLY for the small image. Invoke `usb_bank::boot.load(approvedAddress, service, milliseconds)` once outside callbacks before music starts. Keep polling while waiting. The prototype drains boot events and does not replay them. Check for pending Play commands when integrating the final console.
3. The reader opens FatFs read-only, checks the index and exact size, verifies MMB1 metadata, payload CRC, ID count, Halo root and length and whole-file CRC, then unmounts. CRC checks integrity only. One outstanding READ(10) uses a persistent 2 KiB buffer to keep late completions away from the arena. Wait limits are 250 ms per transfer, 192 requests and 2,000 ms total after selection, checked between polls and during validation. No dynamic allocation in the reader. A failed attempt stays failed until restart.
4. After the player's initialization, bind `panel.m.attacks.bind(usb_bank::boot.published(), player.bank ? &player.flash : nullptr)`. The first pointer stays null on failure. Existing R99 calls that slot “sd” internally. The actual source here is USB. All playing voices point into persistent memory. No sample reads occur during performance.

## Measurements and limits

[Simulation output](simulation.txt) · [Link sizes](links.txt)

The native test executes TinyUSB host, VIA hub, MSC bulk-only transport, FatFs, both MIDI cables, the shared controller callbacks and R99. The memory controller models a single 64-byte bulk packet per endpoint per 1 ms frame following Pico-PIO-USB b186e36's scheduling loop. One ready probe and capacity query precede the timed load. Virtual time excludes enumeration, CPU time, electrical errors and scheduling jitter. R34 measured a native USB controller on Charlie, so its faster times cannot be assumed on Alpha.

| Mode | Fragmented FAT16 | FAT32 | exFAT | Static SRAM | Space to heap limit before allocations |
|---|---:|---:|---:|---:|---:|
| R105 unchanged | — | — | — | 362,388 B | 161,900 B |
| R105 + R96 host | — | — | — | 408,916 B | 115,372 B |
| Host + Halo | 281 ms | 321 ms | 301 ms | 436,520 B | 87,768 B |
| Host + full bank | 1,173 ms | 1,381 ms | 1,193 ms | 490,008 B | 34,280 B |

The FAT16 cases received 281 and 1,173 MIDI messages during preload and checked 165 and 660 lamp packets. Both continued after a 180 ms stall. Missing drive, wrong device, absent index, truncation, corruption, short data, wrong tag, mid-bank removal, a late completion and total budget exhaustion all kept the flash fallback. No write operation was accepted by the controller. [memory.c](memory.c) only populates separate synthetic FAT32 and exFAT test images in host process memory.

After detaching the modeled drive, C5 at velocity 127 matches R98's isolated 11,136 frames at 48 kHz, CRC32 4ba09cca. A separate R105 software show runs 768,000 stereo frames in 48-frame blocks, with four Delta replies. CRC32 values are cdca5ba3 for flash, 2d32d67c for Halo and 69aa1355 for full. Each had two attack voice steals, zero dropped events, zero held notes at the end and a silent Panic block in the interruption run. Delta's composition and the sampled Halo attack are independent.

**Timing remains the main risk.** R96's host uses PIO0 SM0–2, DMA7 and 120 MHz. R105 measured its 961 µs worst block at 150 MHz. A link fit cannot establish the 1 ms deadline at 120 MHz or with simultaneous audio streaming. Runtime heap usage and simultaneous sound-card traffic still require separate observations. R103 measured drive reads with its own separate RAM program. Avoid browsing, USB disk forwarding and sample streaming during the set.

## Reproduce locally

From labs/object-store/usb-bank, with this shared Git clone, Pico SDK bddd20f9, Arm GCC 12, CMake, Ninja, Emscripten, Python, GNU C++ and the existing Probe Hub Git caches. Pinned APC Live 64061fdd9210, R96 025cbda2b334, R98 afd6c8664313, TinyUSB dae3f9a and Pico-PIO-USB b186e36. No device access or network needed.

```sh
out=$(mktemp -d)
bash prepare.sh "$out"
bash sim.sh "$out" > "$out/simulation.txt"
cmp simulation.txt "$out/simulation.txt"
bash link.sh "$out" > "$out/links.txt"
cmp links.txt "$out/links.txt"
sha256sum "$out/NIGHT8-USB.zip"
```

The two rebuilt kit archives matched byte for byte. Simulations run with AddressSanitizer and UndefinedBehaviorSanitizer. Only the original pinned baseline scripts produce their normal UF2s in the temporary tree. The experimental images have no installation procedure.
