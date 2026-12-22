# R133 · Eight voices, 128 native instruments

[Play the A/B comparison](https://ai.dweomyr.it/minimidi/dsp-vm/atlas.html#alpha) · [Player handoff and release](HANDOFF.md) · [All takes](results/shows.csv) · [Each selection](results/changes.csv) · [Hub counters](results/hub.csv)

**One Alpha, one installed player.** A six-note Felt Organ chord kept its code while Neon Brass loaded from USB. The two answering notes started on the new code. Both tails finished. The tour evicted 67 instruments and reloaded the opening sound. The player executed the loaded Arm code from a 64 KiB SRAM pool.

On the web, enable sound, play **16 KiB**, choose **Go to first difference** and switch to **32 KiB**. Each 16-second replay renders the real activation schedule in fixed C++ compiled to WASM. The full mono render must match Alpha's checksum before playback. The lab uses no physical recording.

## Where the switch fails

Alpha ran at 144 MHz with 48-frame blocks at 48 kHz. During the busy section a selection arrives every 100 ms. Its note arrives 70 ms and 13 samples later. A missed change means a note starts at the correct time on the previous instrument. It keeps that sound for the whole note.

| Atlas store | Other stick reads | Runs | Selection to active, p95 / max in blocks | Notes on old instrument per run |
|---|---|---:|---|---|
| Flash | Idle | 1 | 1 / 1 | 0 |
| USB | Idle | 1 | 10 / 10 | 0 |
| USB | 2 KiB | 1 | 15 / 16 | 0 |
| USB | 16 KiB | 3 | 41–42 / 43 | 0, 0, 0 |
| USB | 32 KiB | 3 | 71–74 / 75–76 | 10, 9, 9 |
| Flash | 32 KiB | 1 | 63 / 66 | 0 |

The percentiles use nearest rank over 126 new selections per run, excluding startup and the final recall. Except for idle, each row includes Bravo's eight bars, two MIDI cables, fast 55-lamp repaints every 7 ms, duplex USB audio traffic and scattered verified NIGHT8 reads, as in R112. Background sizes refer to those additional requests. A cold root usually needed three 512-byte sectors. The storage owner finishes a submitted transfer first, even if the requested source is flash. A 32 KiB transfer alone took up to 66.387 ms. The first wrong timbre in `wide1` came at block 3,070. The scheduled performance kept going. The correct reference hash was `e19180ef`. Replaying the actual commit ticks explains every different hash.

**Stress separately.** Sending one request per ms starting at block 2,000 hit Busy at 2,001 on both media. Flash refused 63 requests and USB refused 115. The last USB note kept the previous timbre. At 10 ms flash accepted all requests and USB refused 63, first at 2,010. The boundary handler checks a fresh request before committing a just-completed ticket. These bursts test selection pressure. There is no note on every browse in the short tests.

## Measured latency

The unchanged revision 3 player used the same original module bytes in both stores. Times below are µs measured on Alpha with the hub mounted and no background workload. Fetch sums row and payload transport. Check is the additional time inside Stage. Link includes allocation, copying and fixups. Flip is the commit alone at the 1 µs timer resolution. Total includes inter-core handoff and boundary waits.

| Store and action | Fetch | Check | Link | Flip | Total |
|---|---:|---:|---:|---:|---:|
| USB first root and both dependencies | 23,312 | 822 | 70 | 0 | 26,017 |
| USB Neon Brass while held | 8,783 | 254 | 27 | 0 | 10,023 |
| USB warm Felt Organ | 0 | 0 | 0 | 0 | 0 |
| USB Felt Organ after eviction | 8,787 | 276 | 20 | 0 | 10,017 |
| Flash first root and dependencies | 72 | 820 | 70 | 0 | 3,017 |
| Flash Neon Brass while held | 33 | 258 | 27 | 0 | 1,024 |
| Flash Felt Organ after eviction | 36 | 276 | 20 | 0 | 1,017 |

The six initial note-ons at frame 9,628 first contributed at 9,629. The new D5 arrived at offset 7 of block 470, and its individual contribution first changed the sum at offset 8. The returning D4 arrived at 715,228 and sounded at 715,229. Each difference is **one sample, 20.83 µs**, measured in the digital timeline. Selection and note-on are independent. There is no key-to-ear measurement.

**Preflight matters.** One early boot saw no hub configurations. No USB program was admitted. After directed serial recovery the full four-device tree returned. In the measured build the stick arrived through the VIA hub alongside the sound card and Bravo. The full tree took about 2.83 seconds. The explicit protected map pass took another 4.953 s and 1,687 sectors including the R112 background reference. The flash archive check took 33.849 ms. The map verifies executable rows and files but keeps only their positions. A tour still needed 395 foreground sectors, including the cancelled read. No full code preload or next-note prediction was used. A first root with cold dependencies under maximum traffic took up to 157.017 ms. Arm the opening sound before the first key if its exact timbre matters.

## Digital and memory bounds

- **190,400 measured blocks**, 9,139,200 samples in 15 complete runs. No audio deadline misses, drops, invalid releases or clipping. Worst block 626 µs with USB packetization. Peak magnitude 4,748/32,767 for the eight FM voices and 8,577 on fallback. Eight is the R132 software limit. The simultaneous test overlaps six old and two new voices, without the rest of the travel mix.
- The eight duplex runs returned 1,536/1,536 MIDI replies and 950,730 additional lamp messages. All 56,348,672 background bytes matched. Peak host frame routine 873 µs. No lost ISO frames or underflow. The USB output encoder sent only zeros. Input was reduced to packet counters, including four empty startup packets. The card jacks were empty and local audio stayed off. Bravo exercised the two cables independently of the on-board score. Physical APC keys were absent.
- Revision 2 skipped 1,089–1,180 lamp polling ticks during tested heavy reads. Revision 3 also serviced the lamp clock inside the storage wait. The same 16 and 32 KiB cases skipped 9–10 ticks per take. These control-loop skips are separate from render deadlines. All measured rows here use revision 3.
- The linked diagnostic used 103,908 B text and 217,692 B BSS by Arm size. Peak observed heap end was 319,488 B above SRAM base. Reserving both full 4 KiB stacks gives 320 KiB occupied and 200 KiB remaining, without PSRAM. That includes the R112 stress fixture. The 64 × 1 KiB executable pool has 62 program slots, one sine table and one shared envelope. Stage costs 1,092 B and the verified sector reader 1,660 B. The 130 stored modules contain 70,788 B of executable code, a 1,024 B table and 1,536 B of fixups. The 82,267 B comparison archive also includes the manifest and row table.
- Each media run injects one missing selection at 960 ms and cancels a delayed request at 1,150 ms. Its eventual result cannot replace the active voice. A separate Panic at 1,115 ms during the delay cleared the mix. After serial recovery with host off, both unchecked sources refused execution. The built-in voice played the whole phrase with zero loads and matched `49634990`. Unavailability was simulated. The drive was never unplugged.

## Storage and trust

[Storage evidence](results/storage.txt) · [Build hashes](results/build.sha256) · [Startup, Panic and handback](results/start-stop.txt) · [Browser gates](results/browser.txt)

The R103 RAM writer at `f11c27b5858d` was restricted to additive creation of `miniMIDI/NATIVE01` and its Modules directory. The private TinyUSB copy also rejects failed and short data and status transfers. The installer used the pinned [R132 file list](../r132/results/pack.sha256), verified stick and volume identity, matching clean FAT16 mirrors, 6,314 free clusters, the NIGHT8 index and an absent destination. It published the manifest last. All 943 writes passed immediate readback, 137 syncs completed, and 135 files matched byte for byte both after close and after protected remount. Both FATs and NIGHT8's index passed again. 6,177 clusters remained. Sync uses verified reads and TEST UNIT READY. The stick previously rejected SYNCHRONIZE CACHE, so sudden power loss durability is unknown.

The measurement image has no storage writer. USB uses R132's mapped reader. The flash comparison stores the same independent root, dependency, index and manifest bytes concatenated at a separately verified blank span with constant offsets. Every cold load checks the pinned SHA-256 row, target, ABI, length, payload and fixups. Only explicit commands can play the trusted pack. There is no sandbox for untrusted modules.

## Repeat offline

Use the lab host with the Pico SDK, Arm GCC 12.2.1, Emscripten, the original git objects and the cached R112 dependencies. From `labs/dsp-vm` run

```sh
bash r132/pack.sh
bash r133/check.sh
bash r133/build.sh
bash r133/writer.sh
sha256sum -c r133/results/build.sha256
bash r132/web.sh --prepared
python3 tools/web_assets.py
node r132/browser.cjs http://localhost:8101/
```

These commands do not connect to a board. The writer script only builds the one-shot RAM artifact and runs six disposable tests under sanitizers. The existing destination is occupied. No new installation is needed. The web step assumes the other lab assets are built and the local lab is served. Both device artifacts and the external flash archive rebuilt byte-identically.

[check.cpp](check.cpp) dispatches the fixed source functions directly. [summarize.py](summarize.py) checks ideal and measured commit schedules against the recorded FNV-1a digest over unsigned PCM16 values, note counts, peaks, hub and release counters. [part.hpp](part.hpp) contains the score. [show.hpp](show.hpp) contains the physical two-core benchmark. [adapt.py](adapt.py) adapts a private R112 `e8289ff0df80` tree with 144 MHz, bulk burst on. The physical operator scripts require the live R133 assignment and are retained for audit only.

In the CSVs, `src` is 0 resident, 1 flash or 2 USB. `step` is the interval in ms. `late` counts notes using the previous sound. `misses` counts audio deadlines. `busy` counts refused selections. The per-request `k` and `tick` are request and activation blocks. Zero activation denotes the injected failures. `io` includes verification, `verified` also includes waiting from the request and `elapsed` stops after commit. Intervals use µs. `read` counts the single-sector reads. The browser comparison uses `mid1` and `wide1`.
