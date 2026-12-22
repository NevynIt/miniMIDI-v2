# R142 · Prepare higher octaves

[Try the comparison](https://ai.dweomyr.it/minimidi/mmedia/#r142) · [Board handoff](BOARDS.md) · [Streaming measurements](results.txt) · [Fidelity](fidelity.txt) · [Memory](links.txt)

Start with Dusk at C5, 34 ms, five refill pages. Press **Prepare**, then **Enable sound** and play A and B. Try C6, the octave chord and the single 130 ms stall. For a long stereo comparison choose Tide. Keep the format first, then try PCM16 only and the two mono rates. Use 0 ms to hear filtering without simulated drive latency. Multiple voices can still miss a page in the compact cache.

**Download copy** produces a new ZIP containing Prepared.dspreset and relative Waves files. Extract the folder together. Both SF2 and loose inputs use this portable output. The original is never written. Select a local PCM16 SoundFont program by its one-based position, or open a directory with loose presets and mono or stereo PCM16/24 WAVs. The local worker reads only selected paths. It refuses omitted mappings, unsupported loops, excess capacity and invalid files. Data stays in memory. An active conversion can be cancelled by terminating the worker.

## Choosing a budget

The first two columns below describe the same 22,050 Hz mono PCM16 Dusk in separate ordinary preset folders. The base alone takes 155,149 bytes. The browser quotes extracted bytes, including mapping and WAV headers. ZIP overhead and cluster rounding are extra.

| Prepare setting | Total bytes | Extra pitch bytes | At 34 ms per request |
| --- | ---: | ---: | --- |
| Base only | 155,149 | 0 | Within 192 KiB, use near C4 |
| +12 | 233,055 | 77,906 | Within 256 KiB, C5 clean |
| +12 and +24 | 272,373 | 117,224 | Within 512 KiB, 37 of 37 solo keys clean |
| Nearest root | 272,373 | 117,224 | 27 clean, more treble at C♯4 |
| Six semitones | 437,547 | 282,398 | 6 clean, insufficient warm audio for five regions |
| 11,025 Hz and two octaves | 137,317 | 59,342 | Also clean at C4, C5 and C6 with 68 ms reads |

The 11,025 Hz base saves 77,174 bytes from the rate change alone. The higher pitches then add the listed 59,342 bytes. The small R139 example below uses shorter metadata and 44-byte WAV headers. The portable PCM16 path aligns data at byte 512. These account for the difference between the two Dusk folder sizes.

### Dusk in the reader

The original SoundFont needs 170 ms of simulated setup. The prepared copy needs 238 ms. Each has 6,144 bytes of warm PCM shared across the regions. The compact profile has 16 KiB of PCM in total. Dusk plays to the end of the waveform at each of these keys.

| Key | Demand before → after, B/s | Missed 64-frame blocks before → after | Prepared refills | New bytes | Bytes after one second |
| --- | ---: | ---: | ---: | ---: | ---: |
| C4 | 44,100 → 44,100 | 0 → 0 | 75 | 152,302 | 104,174 |
| C5 | 88,200 → 44,100 | 1,215 → 0 | 38 | 75,128 | 27,000 |
| C6 | 176,400 → 44,100 | 628 → 0 | 19 | 36,540 | 0 |

Original loose Dusk missed 0, 1,206 and 627 blocks respectively. Both input formats produced identical prepared files. At 68 ms the full-rate prepared version missed 2,591, 1,278 and 622 blocks. Replacing just refill eight with a 130 ms delay cost 21 blocks and 1,329 missing voice frames on each prepared root. Keeping the original C4 alone gave it more preload and survived that isolated stall.

The three consecutive notes passed. The simultaneous chord missed 1,335 blocks. With zero delay it still missed 19. R12 examines only the current page when three voices share five rolling pages. Seven rolling pages allow a second page per voice and clear that zero-delay chord, leaving only 2,046 attack bytes total. That trade introduced 64 missed blocks at C4 with 34 ms reads. Keep the standard five rolling pages for the solo comparison.

### Tide at C6

The original [R138 source](BOARDS.md) has 262,144 stereo frames at 48 kHz. The new files below come from the selected-instrument export. The additional bytes in the last column count pitch levels against a base at the **same output format**. The unchanged-depth WAV path carries full PCM24 precision. R12 decodes only the high 16 bits.

| Format | Demand B/s | Missed blocks at 34 ms | Folder bytes | Extra pitch bytes |
| --- | ---: | ---: | ---: | ---: |
| Original PCM24 | 1,152,000 | 1,020 | 1,573,556 | 0 |
| PCM24 with octaves | 288,000 | 1,019 | 2,753,364 | 1,180,170 |
| Straight PCM16 | 768,000 | 1,018 | 1,049,374 | 0 |
| PCM16 with octaves | 192,000 | 1,016 | 1,837,264 | 787,890 |
| Mono PCM24 with octaves | 144,000 | 1,014 | 1,377,108 | 590,346 |
| Stereo 22,050 Hz PCM24 with octaves | 132,300 | 1,014 | 1,265,286 | 542,424 |
| Mono 22,050 Hz PCM16 with octaves | 44,100 | 0 | 422,330 | 181,156 |
| Mono 12,000 Hz PCM16 with octaves | 24,000 | 0 | 231,632 | 99,762 |

At 34 ms, 2,048 / 0.034 gives an ideal ceiling of 60,235 bytes/s. Partial requests still pay the full delay. Both mono PCM16 tiers sustained solo C4 through C6 at their tested roots. At 68 ms even the 12 kHz tier missed seven blocks at C4. Use a resident loop or adequate preload for uninterrupted playback.

The matched board score tests each size from one through eight. At 34 ms the 12 kHz tier passed one simultaneous note or two staggered by 73 ms. The R138 SD trace allowed two in both modes. The resident loop passed all eight, the configured ceiling. That is a lower bound for resident voices only. Neither full-rate stereo version passed a middle-C stream at 34 ms. A measured SD timing sequence still cost the prepared stereo PCM16 solo 12 blocks at C4. See the separate shared-region, split, simultaneous and staggered rows in [results.txt](results.txt).

## Fidelity and limits

[Independent reference](fidelity.mjs) compares 4,096 interior output samples per channel to a double-precision sinc with a four-term Blackman–Harris window and 192 zero crossings on each side. At +12 and +24 Dusk measured 87.77 and 79.72 dB SNR. Simple skipping on this dark signal scored slightly higher. For Tide the PCM16 path scored 64.50–64.57 and 56.08–56.16 dB, ahead of skipping at 58.75–58.79 and 49.51–49.57 dB.

In the 48 kHz R134 render, a 15.5 kHz probe folded to 17 and 14 kHz at C5 and C6. The octave copies measured −89.94 and −89.77 dB relative to the transposed 1 kHz test tone. A cost is audible-band loss just above a split. At C♯4 the original high partial was −3.26 dB, the octave copy −90.73 dB, the six-semitone version −12.73 dB and nearest root −3.26 dB. The Dusk fundamental measured within 0.1 cent on C4, C♯4, C5, C♯5 and C6. First nonzero output shifted by at most one frame, and the final nonzero frame by at most five.

The engine keeps the chosen region through sustain. The bend test changes the existing voice step by +2 and −2 semitones. It models pitch movement without adding MIDI bend handling to R12. Tests include velocity 79/80, pan, linked SF2 channels, tuning, envelopes, loop-until-release, round robin and separate releases. Repeated PCM windows share WAV files. Linked SoundFont channels become simultaneous panned mono regions. No new SF2 bank is written.

The browser reuses the C++ integer filter for supported PCM16 output and [a floating-point filter](filter.js) for PCM24, arbitrary rates and rounded loops. It refuses loop changes over five cents and flags clipping. Local selection is limited to 32 output mappings, 23 WAVs and a 64 MiB uncompressed copy. PCM conversion reads bounded slices up to 64 KiB, with 2 KiB callbacks on the firmware path. The browser holds the finished files and a separate ZIP during download.

## Reproduce

From labs/mmedia with the locked dependencies, Node 22, GCC and Arm GCC 12, Python 3, Emscripten at /opt/emsdk and Pico SDK 2.1.1 at /opt/pico-sdk run

    bash r142/check.sh
    npm run build
    npm run snapshot
    PLAYWRIGHT_BROWSERS_PATH=0 npm test

[check.sh](check.sh) rebuilds the WASM reader and converter and the four SDK configurations per target, checks the matched bank, recreates the reference measurements and compares eight independently prepared folders byte for byte. [check.mjs](check.mjs) supplies the same 1,330 cases to native and WASM playback. Each comparison checks 19 counters and the interleaved stereo PCM16LE CRC32 of all four seconds. The tests use generated source files only.

[play.hpp](play.hpp) uses R134 at e0f16135c36b with R14, R134_SMALL and R12_PAGES=8. One simulated transfer is outstanding at a time. The 34 ms USB profile uses the R103 measurement, repeated in R112. The 68 ms profile doubles it. [sd.json](sd.json) contains the 256 successful 2 KiB loaded cold sequential API times in microseconds from e39b2fb44d33, labs/object-store/r138/results/sd.csv. The trace repeats in file order. Service rounds up to the next millisecond and setup uses the first timing per call. New bytes count completed refills. Demand is a separate estimate before cache reuse. Misses count render blocks and missing voice frames, which can overlap. Performance modes 1–5 are the octave phrase, chord, bend, major triad and velocity test. Board patterns follow [score.hpp](score.hpp).

These are digital tests. No device I/O, physical polyphony, firmware execution times, real-time guarantees or personal media were involved. [BOARDS.md](BOARDS.md) describes the linked memory comparison and the separate on-board measurements.

## Small Dusk example for R139

From labs/mmedia run `node r142/example.mjs /tmp/R142-Dusk` with a fresh destination. The preset and three mono PCM16 WAVs occupy 270,584 bytes together, plus the MIT licence. Keep the Waves directory beside Dusk.dspreset. Open that preset at ordinal 0 with R134 at e0f16135c36b. No reader change is needed.

Play keys 60, 72 and 84 one at a time, velocity 99. Expect about 3.5, 1.75 and 0.875 seconds. The 22,050 Hz copies cover 48–60, 61–72 and 73–84. This favours reliable reads over upper harmonics just above a split. The compact eight-page R134 simulation with five rolling pages had no missing frames on any of the 37 keys at 34 ms per request. At 68 ms even middle C breaks up. This is a generated test instrument. No card or board was used.
