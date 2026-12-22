# R99 · Reed Room

[Open the instrument](https://ai.dweomyr.it/minimidi/dsp-vm/reed.html) · [APC integration](HANDOFF.md) · [Score](results/score.csv) · [Stereo checks](results/render.csv)

**Play take** runs two bars in D minor, plus one second for the echoes. Hold **S F H** for the chord. Press **1** for kick, **6** for the kit bell. Choose **Halo** and tap **A**. Switch from **SD bank** to **Flash only** and try it again. The synth still answers after its sample disappears. **Synth only** lets you hear just the body and original drums.

- **SD bank** uses the full public NIGHT 8 image in memory. Four sample slots play the recorded attacks. Live's oscillator, envelope, tone, X/Y sends and pedal keep the sound alive.
- **Flash only** retains shorter hits and Reed. ID 9 is absent. Live plays the Bell program on the same strip.
- **Reed body** selects a two-operator FM voice or the stock Live triangle with a third harmonic. Tone sweeps the sustained body. It leaves the initial breath clear.
- **Space** holds pedal on the instrument. **Escape** clears it and the tails. A secure 48 kHz AudioWorklet gives live gates. Browsers without it play a bounded tap. The five-second take and WAV export work in either case.

The page includes the C++ player, both public banks and MIT notice. **Save offline instrument** in the details panel downloads one HTML file. The file opened directly in muted Chromium with no network. Physical SD loading, Delta and the amp are outside this offline test.

## Listen at two seconds

At frame 90,000 the kit bell starts. It lasts 6,336 frames in the full bank. At frame 96,000 the crash and D4–F4–A4 need all four slots. The oldest attack gives up 336 frames (7 ms). The three played notes keep their bodies and all releases. The shorter embedded bell has finished by then.

| Same take, 48 kHz stereo PCM16LE | CRC32 | Sample hits | Stolen | Peak |
|---|---|---:|---:|---:|
| Full bank, FM | `374d01d1` | 33 | 1 | 8,849 |
| Full bank, Live triangle | `23b60864` | 33 | 1 | 7,139 |
| Flash, FM | `bab5e634` | 30 | 0 | 8,702 |
| Stock synth and kit | `fea70b06` | 0 | 0 | 7,840 |
| Full bank, send at 0 | `fa7205f1` | 33 | 1 | 8,791 |
| Full bank, tone at 18 | `4303a7c9` | 33 | 1 | 8,424 |

Every take matched sample for sample across native and WASM, at 48 and 64 frames per block. No queue drops, clipped output or held notes at the end. [All 76 isolated checks](results/checks.csv) cover velocities 32/64/96/127. At velocity 127 all 19 sample renders match R98's independent linear reference. The tests also exercise 1,024 kit/key combinations, fractional steps, MIDI pitch extremes, pedal-up, coincident live and sequenced D4, melodic steals, sample exhaustion, missing IDs, old-session disconnects and Panic.

## What fits

The [WeAct link](results/arm.csv) used APC Live at `7abeff13487f` with the same USB disk for each build. Static SRAM grew from 223,860 to 289,860 bytes. The extra 66,000 includes an empty 65,536-byte preload arena. The ARM player itself is 140 bytes. Flash grew by 19,624 bytes, including 16,252 bytes of original samples. No PSRAM or per-frame allocation. See [the handoff](HANDOFF.md) for what to vendor and how to verify the SD-only sound.

**Budget estimate for Alpha.** A 120 MHz core has 120,000 cycles per 48-frame block. GNU Arm 12.2.1 at `-O3 -mcpu=cortex-m33 -mthumb` emitted 243 instruction sites for the unrolled four-slot mix and 20 for one isolated Reed oscillator. Charging every site once per frame for four slots and three FM bodies gives 14,544 instructions. At an assumed 1/2/3 cycles per instruction the [sensitivity model](results/cost.csv) gives **121/242/364 µs**. It charges alternative branches together and counts a whole oscillator that replaces existing work. It excludes the rest of Live, gate allocation, USB, DMA, memory stalls and interrupt load. This is a planning estimate. Only a physical board can establish a deadline pass.

The [host run](results/host.csv) used five timed takes after one warm-up, including event dispatch, the Live patchbay and mixer. Full 48-frame blocks took 3.04 µs at the median and 4.65 µs at p99 on this Linux host. The cheaper body took 2.99 µs and 3.60 µs. Scheduler outliers are included. Keep 48 frames for the player. If the integrated player is tight, try `richReed=false` first and keep all four sample slots.

## Repeat from labs/dsp-vm

Use the shared Git clone with `7abeff13487f` and mMedia `afd6c8664313`, Node 22.12+, GCC, Emscripten, Python, GNU Arm, patch and the lab's SDK. The build extracts both revisions under ignored `build-r99/`. No live checkout dependency.

```sh
bash r99/test.sh        # ASan, UBSan, producer vectors, ownership, APC regression
bash r99/reference.sh   # native, WASM, score, WAVs and M33 instruction model
bash r99/firmware.sh    # WeAct build comparison only, APC's pinned USB cache
```

The audio files are `build-r99/{full,simple,flash,synth,dry,dark}.wav` and matching headerless `.s16le`. Compare CRCs over the PCM bytes. The two pickups at offsets 28 and 47 in the first block guard against timing rounded to a block. For the hosted page run `python3 tools/web_assets.py` after the reference build on an existing lab build, or `bash tools/web.sh` for the whole site. Check a running server with `node r99/browser.cjs http://localhost:8101/`, substituting the actual host address. This uses muted Chromium, a second zero-gain sink, a loopback mirror for secure-context tests and the local HTML file.
