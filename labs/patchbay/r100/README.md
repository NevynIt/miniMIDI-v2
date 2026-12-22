# Still playing · R100

[Play the eight-second rehearsal](https://ai.dweomyr.it/minimidi/patchbay/r100/) · [Offline page](../web/r100/index.html) · [Integration handoff](HANDOFF.md)

Choose **Unplug APC** and press **Play phrase**. At 1.5 s the purple D4 ends. The green D4 lasts another 375 ms. The two other keys hang in the air under their own pedals. Scene B arrives on the next bar.

Try **Old reset** to see all four gates disappear together. The next drum still lands. Then try **Shift + Stop** and **Try Record**. The meter stays flat until a new Play. The page starts silently unless you previously enabled sound, and always waits for input.

## What broke

| Player | Offline observation |
| --- | --- |
| [APC Live 7abeff1](results/baseline.txt) | After the first 48 frames, `Panel::lost()` cleared both D4s. Playback continued. Record after Shift + Stop restarted transport and cleared Panic. |
| [R101 at 3e51dc1](results/baseline.txt) | Detaching the APC already preserved the clip. Emergency mute stopped playback but left four internal sequencer voices and four scheduled events. This measurement concerns retained state only. |
| [R100 adapter](sessions.hpp) | Keys, panel, guest and PC use the same four ownership words. A stale release cannot cut a new note. Losing the panel preserves another keyboard’s held edit pitches. Panic clears the sequencer as well as gates, effects and sample attacks. |

The old reset take uses the original global loss call inside the same sampled score so the six openings match exactly. [baseline.cpp](baseline.cpp) separately runs the original code at both pins. All builds use the real Live controller, patchbay and sequencer. The tests replace physical transport and outputs with memory.

## Two scores

**Four identical pitches** · [Nine exchanges](results/sessions.csv) · [Checks](cases.cpp)

Hold sequenced D4 and three live D4s on Reed. Change Voice to Bell, queue B, switch to Mixer and lift the keys under pedal. At frame 144, remove one source. Repeat with immediate address reuse and overflow, once per keyboard. Three gates survive, including the clip. The sampled build also keeps their three attacks. Scene B starts at frame 96,000 in all nine cases.

- A detach expires two queued packets. Exhausting an input lane drops one new event and expires 32 APC, 16 guest or 32 PC packets. Each case rejects three late packets and a copied release after reuse.
- Reconnect starts with no held notes. The simulated lamp receiver accepts a fresh 55/55 writes on APC remount, including retries after busy replies.
- [Blocked output](stress.inc) covers all 48 positions inside a block, two occupied banks, six queued stereo blocks, 128 input packets and 64 staged events. Even when the Stop packet drops, Shift + Stop clamps at ingress. No write touches the busy bank during 1,000 polls per position. Old epochs, Record and held Play cannot rearm. A fresh Play after idle primes 48 zero frames.

**D minor** · [Event landmarks](results/events.csv) · [Six rendered takes](results/takes.csv) · [Score](score.cpp)

The browser widens the chord to distinguish guest F4 and PC A4. It lengthens the first Reed step to 15 sixteenths. The transport runs at 120 BPM. Times below are zero-based, with 48 stereo frames per 1 ms block at 48 kHz.

| Time | Frame | Action |
| --- | ---: | --- |
| 0–625 ms | 0–30,000 | Clip and APC double D4, guest and PC enter. |
| 750 / 825 / 950 ms | 36,000 / 39,600 / 45,600 | Focus Bell, cue B, change page. |
| 1,000 ms | 48,000 | Lift the three keys under independent pedals. |
| 1,500 ms | 72,000 | Disconnect one keyboard, fill the APC lane, call the old reset or press Shift + Stop. |
| 1,875 / 2,000 ms | 90,000 / 96,000 | The surviving Reed D4 ends. B starts unless Panic cancelled it. |
| 2,125 ms | 102,000 | The Panic take attempts Record. Every sample from the emergency through the end is zero. |
| 2,500 / 2,750 ms | 120,000 / 132,000 | Release pedals, reconnect the missing source. |
| 3,000 / 3,125 / 3,750 ms | 144,000 / 150,000 / 180,000 | Fresh note, stale note-off and pedal packet, real release. |
| 4,000–7,750 ms | 192,000–372,000 | Trade a rising line, then Stop. |

[Native and WebAssembly checks](verify.mjs) compare all 48,000 blocks byte for byte. Muted Chromium independently verifies the same six digests. Each 324-byte row contains 192 bytes of signed stereo PCM16, 55 little-endian lamp words, 20 state bytes and a 16-bit write count. The event CSV uses bit order APC, guest, PC, clip for keys down, with the first three bits for pedals and connections. Session columns show the low byte of each 32-bit test token. The display groups peaks into 25 ms windows.

Full queue and Unplug APC have identical PCM. Across the six takes the peak is 12,681 counts with zero rails. Another 54 interruptions each tried Panic and Record. All stayed silent.

## Reproduce offline

From `labs/patchbay/r100`, [inputs.sh](inputs.sh) extracts local Git objects into ignored `../build-r100`. The two Live pins are `7abeff13487f99edf4a90ba75ce760a6afa2f92e` and `3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433`. It checks R101's copies of R96 `025cbda2b334`, R97 `bd415ab266b6` and R99 `81454abfb2fb`. The embedded 16,252-byte bank has CRC32 `3cc6d644`. No SD or network is required.

```sh
make -j2 check       # native, sampled, eight bars, WASM and Arm objects
make sanitize        # ASan and UBSan on both session suites and six takes
make browser         # build one HTML file, inspect in offline muted Chromium
make link            # optional complete RP2350B safe builds, original and patched
```

Use C++20, Node with Playwright and Chromium, Python 3, Emscripten (`EMS`), Arm GCC and the local toolchain for the pinned Lua roles. The optional firmware link uses the Pico SDK, CMake, Ninja and the cached TinyUSB and Pico-PIO-USB Git repositories selected by R101's `PROBE_CACHE`. The physical host and speaker paths stay disabled. No image is installed.

For the existing local gallery, `make publish` refreshes the page and menu. With Patchbay served on port 8109, run `R100_URL=http://127.0.0.1:8109/ node browser.cjs` and, from the parent directory, `node tests/sound.cjs`. These check the download, controls, navigation, saved consent and immediate mute with browser audio disabled or directed to a null sink.

## Budget and limits

- [Host timing](results/host.csv) records a single x86 run. The slowest of 48,000 blocks took 57,219 ns. Replays write fresh timings to `../build-r100/host.csv`. No board deadline follows from host timings.
- [Arm objects](results/arm.csv) show unchanged player, host and owner sizes of 180,184, 2,848 and 16 bytes on Cortex-M33 and M0+. The largest single compiler-reported stack frame is 304 bytes. Full call depth remains unmeasured.
- [Safe RP2350B builds](results/links.csv) passed the original release checker. Flash went from 456,676 to 456,052 bytes with static SRAM unchanged at 237,824 bytes. The linker gap of 286,464 bytes is an address range. Runtime headroom, physical lamps, USB delivery and real DMA timing remain untested. No panel or audio hardware was used.
