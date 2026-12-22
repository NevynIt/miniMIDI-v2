# Object Store

[Try the file API](https://ai.dweomyr.it/minimidi/object-store/#media) · [Compare USB banks](https://ai.dweomyr.it/minimidi/object-store/#bank) · [Try two read-only drives](https://ai.dweomyr.it/minimidi/object-store/#drives) · [Restore a song](https://ai.dweomyr.it/minimidi/object-store/#restore) · [Try Save As](https://ai.dweomyr.it/minimidi/object-store/#saves) · [Try SD streams](https://ai.dweomyr.it/minimidi/object-store/) · [Open Studio USB](https://ai.dweomyr.it/minimidi/object-store/#studio)

**[R161 · Portable projects](r161/README.md)** loads the same samples from files and simulated FAT volumes. Try the C++ player and replay a routing edit through WebAssembly.

**[R121 · Offline studio through Alpha](r121/README.md)** recovered the full R115 kit from a PC-backed synthetic disk. A separate curated disk served the verified USB bank without exposing the stick. Compare the two read traces and four Reed previews on **Two drives**.

**[R140 · Alpha USB and PiZero SD](r140/README.md)** uses the same client, Tide source, prepared scores and digital checks on both systems. Compare stalls by drive and hear the clean reference for a selected performance.

**[R138 · One file API](r138/README.md)** streamed the original Tide sample from PiZero SD at 48 kHz, stereo 24-bit. A 16 KiB buffer passed all three paced runs. Both 4 KiB tests ran dry. Compare 512 B, 2 KiB, 8 KiB and random reads, try the same save on two virtual filesystems, play the stereo sampler result and download Tide or the sanitized evidence.

**[R103 USB bank](r103/README.md)** passed on Alpha. Compare four starts, preview Halo and download the verified R98 kit. Halo alone took 313 ms after drive selection. The full bank took 1.28 s. Both produced the same digital attack without further disk reads. The SD attempt remains on hold. The SD streams replay uses the earlier R13 card.

**Two drives** runs Alpha’s read-only C++ callbacks on disposable sectors. Read the last sector outside SIMCARD’s partition, try a write, then eject just the card. Download Night keys ZIP and open MMLAUNCH/START.HTM to play without an SD card. In the offline USB test, TinyUSB returned maximum LUN 1 and both disk images matched all 1,600 sectors. R121 tested native USB. Whole-card SD remains unmeasured. [Builds, evidence and integration](r114/README.md)

**Restore** snapshots JAZZ 90 and opens DAYBREAK. Apply **Song only** to keep Soft Keys, the low-pass filter and your controller assignments. Compare all 350 delivered events with **Full performance**, then hide Chime.wav and try both again. Save REMIX and choose the next boot separately. [R91 replay and firmware handoff](r91/README.md)

**Save As** opens a disposable copy of NIGHT 8. Save it as JAZZ 90, change the mix and interrupt a replacement. Compare the last verified ZIP with your edits in memory. Choose a boot performance separately and restart with or without the virtual card. All 4,036 simulated interruptions exposed a complete old or new state. In 617 cases the two FAT copies disagreed and further writes were blocked. [R65 replay and R54 handoff](r65/README.md)

**SD streams** replays timed 2 KiB reads from board A. Start at eight streams with 8 KiB each, jump to the slowest read, then try **8 streams at 2×**. Dropping to four brings 16-bit stereo demand back within the card’s measured throughput. Scrub the graph to see each buffer just before refill. The summary covers all 1,024 requests. Export gives the original times in microseconds. [R13 measurements and model](r13/README.md)

**Studio USB** compares two RP2040 builds of the page server. Moving the original Studio kit to a USB drive saved **770,932 bytes of flash** including the host, filesystem and fallback costs. Switch kits, inspect the manifest, or simulate pulling the drive during a read. The same [C++ service](r34/service.hpp) runs in WebAssembly and withholds incomplete snapshots. Reconnect to download the six verified files. [R34 results and transport limits](r34/README.md)

## Musical previews

Playback always waits for **Play preview** or **Replay**. Choose **Enable sound** once. Labs on the same origin share `minimidi.sound` in local storage (`on` or `off`). Missing or invalid settings default to off. **Mute sound** stops playback across open tabs. Hiding or leaving a page stops its preview and keeps the preference. With storage blocked, the choice lasts for the current page. No microphone, external MIDI device or physical media access is involved.

| View | What the preview plays |
|---|---|
| USB bank | Four C5 strikes at velocity 127 from R98. Each 11,136-frame render matches the physical Halo PCM checksum. |
| File API | A fresh virtual FAT32 or FAT16 volume saves and reopens Tide. The R134 sampler renders four stereo notes from the verified 24-bit WAV. |
| Two drives | Night keys plays the flash launcher’s eight-note phrase on triangle voices. The downloaded keyboard also plays single notes. |
| SD streams | A plucked arpeggio follows 1,024 measured reads at 64 reads/s, the selected rate and live buffer levels. Empty voices rest. The trace contains no library audio. Replay uses the current read position. |
| Studio USB | The first 12 seconds of Afterglow, using 354 events from the kit’s own sequencer and browser instruments. The MIDI test slows the transfer’s note pairs by 64× and remains available during drive failures. |
| Save As | NIGHT 8 through the sampler and Ember, checked against the displayed events and scaled to the current mix level. |
| Restore | The working copy, original snapshot or **After apply**. The last choice rehearses the pending mapping in an isolated WebAssembly instance and verifies the proposed settings before playing. |

The Studio preview omits Lua automation and the original synth programs. The downloadable kit remains the measured USB fixture. Its files are never executed by the workbench.

Save As and Restore each write to a separate in-memory FAT16 image generated from mMedia’s redistributable R46 pack. Studio USB uses read-only images with one recorded wait per logical read. Its MIDI counter covers simulated time, including 20 ms after the request finishes. The board and PC timings come from the physical runs. These results do not predict RP2350 or PSRAM performance.

## Run locally

From the repository root in the Labs container, use the following commands.

```sh
cd labs/object-store/web
bash build.sh
python3 serve.py
```

Open [the local server](http://127.0.0.1:8105/) or copy `build/Object-Store.html` to a computer with a current browser supporting WebAssembly and gzip DecompressionStream. The standalone file works offline. The hosted version serves only the page and its mark on port 8105.

The build uses Git, Make, CMake, Ninja, GCC, Arm GCC, Python 3, Emscripten, the Pico SDK and Probe Hub’s TinyUSB checkout. Override `PICO_SDK_PATH` or `PICO_TINYUSB_PATH` as needed. It extracts R98 from `afd6c8664313` and verifies the Halo render against the four R103 loads. It builds USB Descriptors’ Studio from commit `8919e89` in a temporary directory. Set `STUDIO_DIR` to an existing matching Studio build to skip that step. Both kits must reproduce the [recorded USB response hashes](r34/usb/wire.sha256). The page includes ChaN’s FatFs and the licensed Space Grotesk and IBM Plex Mono fonts from [Sequencer](../sequencer/web/fonts/).

The R138 step builds the pinned R134 sampler and common file client, checks SD and USB model outputs against the same sample and phrase digests and verifies the measured read report. See [R138](r138/API.md) for source pins.

The R65 step also needs Node 22.12+ and local Git commit `a26b3941703a`. It regenerates the clean card, tests interruptions and compares native and WebAssembly results to [the recorded commands](r65/replay.jsonl) before bundling.

With the server running, run `node check.cjs` from the same directory in another shell. Playwright checks all 240 reference buffer cases, CSV exports, both Studio ZIPs against the USB captures, all three R65 performance ZIPs, interrupted saves, boot and late insertion, media failures, navigation, responsive controls and offline operation in Chromium.

The R91 build also uses GNU patch and pinned local Sequencer and DSP-VM sources. It verifies both native storage profiles, the browser engine and four Arm component links before publication. Run `node web/check.cjs` from this lab directory against the running server for the silent browser checks.

Run `node web/check-sound.cjs` from this lab directory while the server is running. It uses muted Chromium with a disconnected audio graph, checks digital render hashes and verifies the home link on the live page, gallery copies and standalone file. The gallery snapshot in `docs/showcase/demos/object-store/` keeps `/minimidi` until the Pages build rewrites the link for its output depth.
