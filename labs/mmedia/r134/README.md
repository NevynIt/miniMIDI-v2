# R134 · Alpha USB sample reader

[Try the reader](https://ai.dweomyr.it/minimidi/mmedia/#r134) · [Alpha example](example.cpp) · [Measurements](results.txt) · [Checks](check.sh)

Use one **22,050 Hz mono voice at its root** for the first streaming check. Try Dusk at C4, then C5. The second note outruns the simulated drive. Use Wood and Switch for full preload, and Lantern to test reuse of a resident loop.

All tests use generated files. The browser runs the compact C++ reader and R12 sampler in WebAssembly. The hardware build is a link check with a disconnected disk driver. R136 owns the real volume, USB host, APC, display, concurrency and hardware measurements.

## Pinned inputs and reproduction

Use mMedia commit `e0f16135c36b`. From a checkout that can see the lab commits, extract the headers and example for APC.

```sh
mkdir /tmp/r134-reader
git archive e0f16135c36b labs/mmedia/r134 labs/dsp-vm/sampler/{player,crc}.hpp |
  tar -xf - -C /tmp/r134-reader
```

For the full checks, run the following in `labs/mmedia` with the locked Node dependencies and local Chromium installed. The checks use Node 22, Python 3, GCC 12, Arm GCC 12, CMake, Ninja, Pico SDK 2.1.1 at `/opt/pico-sdk` and Emscripten at `/opt/emsdk`.

```sh
bash r134/check.sh
node r134/fallback.mjs /tmp/R134-Lab
(cd /tmp/R134-Lab && sha256sum -c SHA256SUMS)
```

[check.sh](check.sh) creates an isolated sparse disk file, builds both profiles with ASan and UBSan, checks the WASM rebuild, compares indexes and stereo renders, and links the compact SDK example. No device is opened or mounted. [results.txt](results.txt) is stdout with temporary build paths removed. The R12 player, R14 grid and RP2350B board definition come from `7abeff13487f`. [R46](../r46/) supplies the verified Reed, Halo and Pocket inputs. [R76](../../dsp-vm/r76/deck.hpp) informed old-note ownership. R103 at `f11c27b5858d` supplied the FAT16 and read-time baseline.

The generator refuses an existing output folder. It produces four loose presets, six original WAVs, a guide, an MIT licence and checksums. The web download contains the same musical files, guide and licence. These are lab examples. Only the R136 operator may stage a separate example folder after a complete search and the checks in “Play the USB library” in the primary checkout’s R9-NIGHT.md. Skips, a failed load or a timeout leave availability unresolved.

## Integrating on Alpha

Use C++17 with the same defines in every translation unit, and include directories `labs/dsp-vm`, `labs/mmedia/r134` and the configured FatFs directory. Include [audio.hpp](audio.hpp) for the two-slot example or [reader.hpp](reader.hpp) for indexing. No heap, browser, filesystem dependency or converted sample pool is required by the reader.

| Budget | Compact | Larger |
| --- | ---: | ---: |
| Compiler definitions | `-DR134_SMALL -DR12_PAGES=8 -DR14` | `-DR12_PAGES=16 -DR14` |
| Regions / files including preset | 32 / 24 | 128 / 64 |
| MMI1 bytes including all paths | 4,608 | 16,384 |
| Reader including scratch | 12,304 B | 24,592 B |
| PCM per player | 16 KiB | 32 KiB |
| Default rolling pages | 5 | 6 |
| Arm example static data + BSS | 76,972 B | 146,604 B |

The Arm object includes one reader, two stable slots, a 48-frame stage, one FatFs handle and a walker. The compact RP2350B **no-flash test link** adds the SDK, read-only FatFs, mount, two-line FAT cache, 32 preset summaries, a 2 KiB transfer buffer and stereo output. It uses 38,528 bytes of text, 368 bytes of data and 86,944 bytes of BSS. Budget stack, heap and integration queues separately. The test reserves a 4 KiB stack and a 2 KiB heap. Check the combined application map and stack high-water marks on target.

### One storage owner

1. Rebuild `ff.c`, `ffunicode.c` and users of `ff.h` with the same `ffconf.h`. For the reported FAT16 volume, use `FF_FS_READONLY=1`, `FF_FS_TINY=1`, `FF_FS_MINIMIZE=0`, `FF_USE_LFN=1`, `FF_MAX_LFN=255`, `FF_LFN_UNICODE=2`, `FF_LFN_BUF=765`, `FF_VOLUMES=1`, `FF_FS_RPATH=0` and 512-byte sectors. The measured link uses `FF_FS_EXFAT=0`. R103’s minimized build omits directory and seek operations.
2. Keep the existing single USB host. [fatfs.hpp](fatfs.hpp) supplies `r134::Fat` and `Walker`. Pump USB and the watchdog in the disk driver during waits, enforce a deadline and check for removal. Keep FatFs calls off the render thread and out of callbacks. Optionally put `FatWindow<4>` below FatFs as in [fat.cpp](fat.cpp). Bind it after mounting. Clear it on removal, before remount or any write. Change `Fat::epoch` on each mount and close old handles. A mounted session assumes immutable originals.
3. Call `walk.begin("")` for root. Each `step(false)` yields one entry for a folder page. Use `step(true)` for depth-first discovery. Copy `walk.path` before advancing. Treat only `Event::end` with no skipped entries as a complete traversal. Keep at most 16 directories including root and 1,023 UTF-8 bytes per path. Use the full path and preset ordinal for identity, even with repeated display titles.
4. Call `reader.page(io,path,first,generation,items,32,written)` to get a window of preset names. `Info.count` is the total, `bank` and `program` come from the SoundFont. Loose presets have ordinal zero. The title is a display hint up to 63 bytes. A listed candidate still needs validation. For a single summary use `describe`. `Fat::poll` or `IO::alive` may report `reader.reads` and `reader.transferred` and cancel obsolete work. Never re-enter the reader there.

### Publication and refill

1. Give the loader an idle `Slot` at a stable address. `slot.prepare(reader,io,path,ordinal,generation)` builds one MMI1 index, primes all matching starts and rechecks file stamps. Report `reason(error)` and the individual `warning(flag)` bits in `slot.s.warnings`. Oversized selections return `Error::limit`. Retry with `reader.lo` and `reader.hi` set to an explicit inclusive key window, then restore 0–127. All matching velocity layers are retained and `reduced` identifies the narrower range.
2. Use a release/acquire queue to transfer successful completion to the audio owner. `stage.activate(slot,wantedGeneration)` refuses stale generations and a second switch while a prior slot is retiring. Keep the current sound through errors. `note`, `off`, `sustain` and `panic` run on the audio owner. Releases of a key held across a change go to its older owner first. `stage.render48(left,right)` drains 64-frame R12 blocks at 48 kHz. Buffered audio can defer a new event by up to 48 frames. Panic clears the carry.
3. For each sounding slot, the audio owner calls `player.request()` and queues a copy of `cache.request`, slot identity and generation once per pending page. The loader calls `slot.s.read(io,q,staging)`. On return the audio owner calls `slot.supply(id,q,staging)`, or `slot.discard(id,q)` after a failed transfer to allow a fresh request. Give sounding voices priority. Use a media-presence check independent of menu cancellation for older voices. Recycle only `stage.retire()` after key releases, tails and requests finish. The example supplies the boundary methods. Thread scheduling and transport queues belong to the host.

For another storage backend implement [IO](adapter.hpp) with a 32-bit file size and revision, exact reads of at most 2,048 bytes and an optional cancellation callback. The in-memory index uses zero file CRCs until sealed. Interactive checks compare identity, mount generation, size and timestamps. Same-size edits preserving the timestamp need a stronger revision or a prior fingerprint. `reader.audit(io,slot.s)` seals all selected files on the first pass, compares them thereafter and detects the tested single-byte change. It reads a whole SF2 when called. Reserve it for offline verification.

## Results and limits

Both profiles matched **14 complete reference indexes byte for byte** after sealing. The [R12 DOM indexer](../src/indexer.js) and existing R12 WASM player supplied the reference. The dry 48 kHz stereo checksums, attacks, releases and peak voices matched, including transposition, key and velocity boundaries, linked channels, pedal, loop-until-release, round robin and release samples. A 512-region SF2 returned a capacity error, then retained all 32 regions on keys 60–67 using eight compact metadata reads. The handover test rejected stale and failed replies, sustained the old notes through SF2 → loose → SF2 and checked panic and late refill rejection.

At **34 ms per logical request** the compact profile gave the following results. Each transfer, including a partial one, paid the full delay. Readiness includes metadata and starts. Directory traversal and CPU cost are separate.

| Original | SoundFont / loose ready | Cached PCM | New bytes after note | Result |
| --- | ---: | ---: | ---: | --- |
| Wood | 136 / 136 ms | 3,200 | 0 | Full preload, rapid strikes |
| Switch | 272 / 340 ms | 10,200 | 0 | Split at key 60, extra layer at velocity 80 |
| Dusk | 170 / 170 ms | 6,144 | 148,206 | 3.5 s tail at C4, 74 / 73 refills |
| Lantern | 204 / 238 ms | 8,192 | 0 | Two 2.5 s sources, six voices, resident loops under pedal |

The four warm attacks first produced nonzero output at frames 3, 3, 4 and 8. This excludes the input path and devices. Dusk at C4 consumed 44,100 bytes/s against an ideal 60,235 bytes/s. C5 and sustained 68 or 130 ms delays at C4 missed data. At 68 ms, C3 matched its zero-delay render. A 400 ms outage introduced gaps and resumed with advancing playback time. The compact R46 Pocket kick missed 62 blocks when sharing the attack budget with all eight hits. A keys 36–38 window kept kick and snare and restored the kick checksum with zero misses. The larger profile passed the full-kit kick check.

The [sparse FAT16 image](fat.py) is 2,000,000,000 logical bytes with alternating low and high clusters. The first entry was usable in step one and discovery resumed. The walk ended at step 467 with 444 entries, eight SF2 files, two loose presets and an 839-byte path. The last 32 of 384 preset summaries needed five logical reads. The two-line FAT cache cut compact setup of the distant preset from 59,842 to 75 disk commands on this intentionally severe layout. For **actual FatFs command sequences**, the model charged either 34 ms per command or 2 ms plus 8 ms per sector. Both formats kept the C4 checksum with zero misses, including a single 130 ms delay on refill 32 in the scaled model. Physical seek costs, USB contention and sustained polyphony remain open.

[results.txt](results.txt) lists the key, request delay, injected outage, estimated load time, preload requests and bytes, resident/total regions, first nonzero frame, successful refill count and bytes, reads after one second, starved blocks, missing voice frames, failed reads and stereo CRC. The Light.sf2 groups run in the table order above, with extra pitch and fault cases for Dusk.

The reader accepts uncompressed PCM16 SF2 and loose Decent Sampler XML with mono or stereo PCM16/24 WAVs. R12 drops the low byte of 24-bit samples. Custom modulation, effects, scripts, nonstandard generators, loop crossfades and unsupported mappings produce warnings or an explicit error. Compressed SoundFonts, sm24, ROM samples, packed libraries, DTDs and external entities are unsupported. Missing required WAVs fail the load. The bounded XML subset accepts 20 nested elements, 47-byte tag names and 1,023-byte mapping values. Metadata work stops after 8,192 fills or 131,072 parsing steps. These limits prevent a corrupt preset from consuming unbounded resources.
