# Reflections · R130

[Open Reflections](https://ai.dweomyr.it/minimidi/patchbay/r130/) · [Offline page](../web/r130/index.html) · [R123 preset and silent acceptance check](HANDOFF.md)

**Try the last chord.** Select **Two echoes → Held chord → Play**. Alternate **Dry Reed** and **Echo solo**. In **Bypass**, both inputs move while their difference stays flat. Choose **Lose Charlie** and switch to **Main**. The chord still runs through the red bands.

**Find the secret answer.** Choose **Hidden Halo → Stereo → Play**. Switch between **Mono** and **Solo Halo**. Then choose **Right +1 frame** to expose the leak. Only the leak preview is amplified 16×. The meter and trace show original samples. Sound requires a gesture and follows the Labs preference. Press Escape for Panic.

## What survives subtraction

Each [take](results/takes.csv) runs for eight bars at 120 BPM. Times below are zero-based, aligned stereo frames at 48 kHz. The send starts at A block 103. At receive block 106 the first dry and return samples agree in time. A block holds 48 frames. The transport hop adds 144 frames before endpoint buffering. The musical echo starts another 6,000 frames after its source.

| Check | Measured result |
| --- | --- |
| Bypass | 170,932 nonzero samples on each side. All 768,000 differences are zero. |
| Reed alone | First nonzero dry at 50, first isolated tap at 6,050. Every sample matches the independently calculated two-tap return. |
| Bar-five break | Bravo enters at 414,048. Its octave overlaps Charlie on 25,133 nonzero frames. The played F4 at 440,448 keeps its 51 ms hesitation. Its octave starts at 446,448. |
| Loss | 255 rejected blocks. The complete Main stream matches the other three takes byte for byte. |
| Stereo answer | All 31,651 nonzero Halo frames recovered. The mono fold matches the backing on all 768,000 frames, including 4,096 with both parts sounding. |
| One frame late | A 20.83 µs slip leaves 30,461 nonzero samples with a peak of 345 PCM counts. Peak stereo input was 6,462. No rails. |

[Per-signal measurements](results/signals.csv) · [Frame trace](results/trace.csv) · [Source events](results/score.csv) · [Standalone check](results/probe.csv)

## How to reproduce it

From `labs/patchbay/r130`, run the following with the local Git objects available. [inputs.sh](inputs.sh) writes only inside the ignored build directory. The small R123 test uses C++17. The rehearsal uses C++20, Python 3, Node, Arm GCC, Emscripten via `EMS` and the existing Playwright Chromium installation.

```sh
make probe            # two signed impulses across a block boundary, fault tests and tail
make -j2 check        # native, WASM, Arm objects and checked CSVs
make sanitize         # ASan and UBSan
make browser          # self-contained page, muted Chromium, no device APIs
```

`make publish` refreshes the existing lab menu, standalone editor and Reflections copy. For a local checkout with the lab already built, serve the parent directory's `dist` with `python3 -m http.server 8109 --bind 0.0.0.0 --directory ../dist` if needed. Run `R130_URL=http://127.0.0.1:8109/ node browser.cjs` here and `node tests/sound.cjs` from the parent directory. The consent, playback, mute and navigation checks use a muted browser with a null sink.

## What is real in the model

- [render.cpp](render.cpp) runs the Fixed16 APC Live player at `3e51dc1857a7` with separate Reed and backing outputs on its two monitor channels. The verified R98 stage bank at `afd6c8664313` supplies the sampled attacks and Halo ID 9. Its 64,648 bytes have CRC32 `bf5ab681`. This is a local immutable bank.
- [score.py](score.py) takes R125 `d51f31f6a659` played and grid events, replaces the break with its exact Reed/Bell trade, and uses the saved Delta notes for Halo. Kit and bass are an original backing with a rest from frame 384,000 through 575,999. The last chord has a live pedal and a second sequenced A4. Part 8 in the CSV feeds Bravo's note batch. Part 9 triggers Halo locally. Kit keys are offsets from APC Live's kit root.
- [rig.hpp](rig.hpp) runs R117 `8824ebaa0cff` placement, R119 `a1457522b30f` Bravo and Charlie, and R120 `a651c54991da` fixed rings, input checks and gate. The fixture simulates boot discovery, votes and delivery. Delay taps are the original signed input divided by two after 6,000 frames and by four after 12,000, each truncated toward zero. Bravo receives the four selected Reed gates 6,000 frames later. Half its octave joins the right channel during the break.
- [reflections.hpp](reflections.hpp) computes right minus left in 32 bits before level. The raw wet channel and independent dry copy guard alignment. For Halo, the second stereo pair is backing plus Halo and backing minus Halo. Half the difference recovers Halo. R120's actual mono average recovers backing. For the slip test, subtract a backing-only fold with the same late right side so backing transients cannot masquerade as Halo.

### When Charlie leaves

| Frame | Deliberate fault or recovery | Result |
| ---: | --- | --- |
| 414,833 | Frame 17 repeats frame 16 in a resealed block. | Counter failure. The clean solo was −697. Main remains 610. |
| 673,967 | Right sample 47 is damaged with valid counters. | The entire pair clears, including the first 47 frames. |
| 675,840 | Charlie boot changes from 517 to 518. | The old return is refused. Main remains 4,019. |
| 687,840 | Fresh A/B/C approval takes effect at revision 3. | Three old in-flight returns are excluded. |
| 687,984 | First admitted new pair. | Dry is present with no old echo. |
| 693,984 | New room has 6,000 frames of history. | Isolated wet is −884. |

The trace reports `status` as 0 ready, 2 unavailable or 3 payload slip. R120 `wire` values 6, 7 and 8 identify boot, revision and counter failures. `heard` uses A/B/C mask bits 1/2/4 before gains. The trace's Main includes the local backing. The small R123 probe runs on Reed alone.

## Budget and limits

[verify.mjs](verify.mjs) compares 64,000 complete 1,168-byte rows across native and WASM. Muted Chromium independently matched all four digests. Another 28 interrupted renders stayed stopped. [One host run](results/host.csv) took at most 61,358 ns per 1 ms step, including the simulated workers. There were no dropped events or stolen sample voices. Timing varies with host load.

[Arm GCC 12.2.1](results/arm.csv) reports 754 bytes of object text and 288 bytes of static storage for the Alpha M33 monitor. Charlie's M0+ attachment uses 488 bytes of object text and no new persistent state. Their largest single function frames are 64 and 232 bytes respectively. Reuse Charlie's existing delay and reserve Aux 8/9 explicitly. These are incremental object measurements. Total linked headroom, physical lane reliability, stack depth and hardware deadlines remain open. No panel, speaker, mic, USB device or SD was used.
