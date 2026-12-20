# Object Store

[Try SD streams](https://ai.dweomyr.it/minimidi/object-store/) · [Open Studio USB](https://ai.dweomyr.it/minimidi/object-store/#studio)

**SD streams** replays timed 2 KiB reads from board A. Start at eight streams with 8 KiB each, jump to the slowest read, then try **8 streams at 2×**. Dropping to four brings 16-bit stereo demand back within the card’s measured throughput. Scrub the graph to see each buffer just before refill. The summary covers all 1,024 requests. Export gives the original times in microseconds. [R13 measurements and model](r13/README.md)

**Studio USB** compares two RP2040 builds of the page server. Moving the original Studio kit to a USB drive saved **770,932 bytes of flash** including the host, filesystem and fallback costs. Switch kits, inspect the manifest, or simulate pulling the drive during a read. The same [C++ service](r34/service.hpp) runs in WebAssembly and withholds incomplete snapshots. Reconnect to download the six verified files. [R34 results and transport limits](r34/README.md)

The workbench is silent and self-contained. It uses recorded RP2040 timings, a buffer model and synthetic read-only FAT16 images. It has no hardware access and contains no samples from the SD library. The virtual drive uses one recorded wait per logical read. Its MIDI counter covers simulated time, including 20 ms after the request finishes. The board and PC timings come from the physical runs. These results do not predict RP2350 or PSRAM performance.

## Run locally

From the repository root in the Labs container, use the following commands.

```sh
cd labs/object-store/web
bash build.sh
python3 serve.py
```

Open [the local server](http://127.0.0.1:8105/) or copy `build/Object-Store.html` to a computer with a current browser supporting WebAssembly and gzip DecompressionStream. The standalone file works offline. The hosted version serves only the page and its mark on port 8105.

The build uses Git, Make, CMake, Ninja, GCC, Arm GCC, Python 3, Emscripten, the Pico SDK and Probe Hub’s TinyUSB checkout. Override `PICO_SDK_PATH` or `PICO_TINYUSB_PATH` as needed. It builds USB Descriptors’ Studio from commit `8919e89` in a temporary directory. Set `STUDIO_DIR` to an existing matching Studio build to skip that step. Both kits must reproduce the [recorded USB response hashes](r34/usb/wire.sha256). The page includes ChaN’s FatFs and the licensed Space Grotesk and IBM Plex Mono fonts from [Sequencer](../sequencer/web/fonts/).

With the server running, run `node check.cjs` from the same directory in another shell. Playwright checks all 240 reference buffer cases, the CSV exports, both ZIP files against the USB captures, missing and corrupt media, removal and recovery, navigation, responsive controls and offline operation in Chromium.
