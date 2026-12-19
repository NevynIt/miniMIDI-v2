# R01 · Hearing two speakers on both microphones

**19 December 2026 · physical YD-RP2040 bench · 12:00–12:19 UTC**

Both microphones picked up both speakers. B gave the stronger reading for each
speaker. C into A was the hardest path to distinguish from the music. We stopped
both level series early on spectral warnings. Neither warning establishes the onset
of speaker distortion. The three boards are back on the [silent workbench](handback.log).

## Levels to use for a later, separately authorized check

These are digital peak levels for the same short, faded 1 kHz stimulus. Keep the
speakers off by default. A future trial starts near silence again.

| Speaker | Suggested test level | Last lower step before the warning | Stop |
| --- | ---: | --- | --- |
| A | **−64 dBFS** | −60 dBFS, tone distinct on both mics, no resolved harmonic | −56 dBFS, near 2 kHz on both |
| C | **−60 dBFS, provisional** | −56 dBFS, no clear warning but music masks the tone | −52 dBFS, near 4 kHz, flagged on B |

The suggestions are 4 dB below the last unflagged step. C has **no verified clean
limit**. Use its value only for a quiet-room recheck. Neither suggestion applies
to sustained output, music, another gain strap or a different speaker. We did
not reach the preselected −40 dBFS ceiling. There were no measured supply,
load, SPL or speaker rating figures. No live feedback or simultaneous playback.

## What reached each mic

Figures below use the same −60 dBFS drive for a direct comparison. The first
column of measurements isolates the tone. RMS and peak cover the whole response,
including room music. All levels are dBFS relative to that mic's 24-bit input.
Margin is dB above the local spectral background. See the [complete table](levels.csv).

| From → to | 1 kHz peak | Margin | RMS | Peak | Phase consistency across lower steps |
| --- | ---: | ---: | ---: | ---: | ---: |
| A → A | −91.59 | 21.75 | −75.85 | −64.39 | 0.996 |
| A → B | −73.54 | 24.65 | −62.16 | −52.45 | 1.000 |
| C → A | −99.47 | 5.26 | −76.35 | −65.66 | 0.986 |
| C → B | −80.12 | 8.44 | −65.53 | −54.24 | 0.987 |

At A's suggested −64 dBFS, the two 1 kHz peaks were −95.30 and −77.64 dBFS,
15.20 and 20.88 dB above their respective backgrounds. Individual C readings
were mostly masked. Across C's five pre-warning steps the drive rose 16 dB,
the 1 kHz line rose 19.05 dB on A and 15.64 dB on B, and the phases stayed
within 26° and 28° respectively. B's two responses were roughly 18–19 dB
above A's at the common level. The room, position and input sensitivity are
confounded. No gain calibration or stereo balance should be inferred.

### Separating the test from the music

- With zero amp samples, the two meters varied together. The first −72 dBFS
  test had matching room peaks near 396, 1152–1153 and 1496 Hz in both mics.
  A line near 2 kHz fell by 25.31 dB and 33.84 dB at the **same** drive when
  repeated. We kept both readings in the log and used the repeat for the
  level comparison. No ambient recording was taken between tests.
- [Analysis](../../../experiments/r01/analyze.py) uses a Hann window on the
  middle 100 ms. H1–H5 in the CSV are peak estimates at multiples of 1 kHz.
  Each margin compares a line with the median 40–150 Hz either side in 10 Hz
  bins. Below 15 dB on H1 a single response is inconclusive. The `apparent`
  column is the combined H2–H5 amplitude relative to H1 in dB. It includes
  background, so it cannot be used as a distortion measurement. With a clear
  H1 the software flags a ratio over −30 dBc if any harmonic is at least 12 dB
  above its local background. Both mic readings were reviewed between steps.
- [Phase comparison](phase.log) uses the length of the average unit vector of
  the 1 kHz phase across the four A and five C **pre-warning** steps. A value
  near one means the tone returned at a similar phase after each shared
  start. Each exceeded the strongest of 24 neighboring comparison bins
  (0.65–0.90). The response slopes in dB per dB were 1.00, 0.94, 1.35 and
  1.00 in table order. C → A had 2.72 dB scatter in gain, versus at most
  0.60 dB elsewhere. This is evidence for a repeatable response, with few
  observations and no isolation test for electrical coupling.
- On **A at −56**, H2 margins jumped from 4.66 and 2.03 to 24.60 and 27.42 dB.
  The line peaked near 1997 Hz and drifted 188° and 196° over six 20 ms windows
  while the 1 kHz phase varied by at most 13°. Music is a plausible contributor.
  We ended A there and [verified idle](offA.log) before C.
- On **C at −52**, H4 margins rose from 6.32 and 1.79 to 12.65 and 12.09 dB.
  Only B cleared the H1 test. The near-4002 Hz line faded by 18.3 and 9.1 dB
  during constant drive. We stopped C there too. The frequency estimates
  interpolate a 160 ms window and cannot resolve individual sources a few Hz
  apart. Neither mic, amp nor speaker can be singled out as the cause.
- We reviewed the private mic responses numerically, as Jill requested.
  There was no physical headphone output in the container and no human
  playback assessment. The measurements cannot rule out audible rattle.
  The clips stayed private on the bench. No recording is in this report.

## Timing, stop and recovery

1. [Exclusive access](exclusive.txt), [probe and pins](probe.log), [initial
   identity and full image readback](baseline.log). Jill confirmed the
   installed local wiring, isolated outputs and external supply. See the
   [fixture and safety procedure](../../../experiments/r01/README.md).
2. [Installation](install.log) and [meter log](measurements.log). With the
   first flash-executing build B's worst servicing gap reached 65 µs. A
   aborted on an empty TX queue at the first zero-only start. The terminal
   reported `starved` before a complete frame. This error went to stderr,
   hence the interrupted 12:08:28 entry. [Rechecked idle](recover.log),
   moved execution to internal SRAM and repeated B then A. A's first pre-level
   peaked at −27.92 dBFS with zeros and settled to −69.36 dBFS post. Check
   the startup transient independently of the test tone.
3. [Idle after stop tests](idle.log). With zeros, a local mute at 200 ms
   ended all loops at 200.248–200.252 ms. With host pulses withheld after
   150 ms they ended at 192.950–192.955 ms. Those are board elapsed times,
   before the 3 ms silent tail. A reports `timeout` for either stop, B and
   C report peer withdrawal.
4. Twelve individually reviewed 160 ms bursts, 24 private responses, 184,320
   retained mono samples checked against CRC and on-board peak and energy.
   Each board counted 20,160 frames per complete trial in 420.001–420.003 ms.
   Worst service gap 4 µs, maximum backlog one complete frame. **Zero reported
   dropped frames, clipped samples or new UART errors** across these bursts.
   The largest response peak was −44.61 dBFS. There is no independent
   logic-analyzer count of I²S edges.
5. The 12:18:05 zero-data reference was −74.63 / −59.38 dBFS RMS. The final
   12:18:27 zero check was −74.53 / −60.10 dBFS with room music. [SWD
   verified stopped clocks and low DIN](off.log). Restored C, A, B and
   [verified twice](handback.log) against all 49,152 payload bytes per
   board, advancing heartbeats and disabled GP18–20 outputs. C saw two
   hubs, Studio, the USB audio adapter and APC. SWD deselected, bridges
   off, operator service stopped. No change to probe or registry. No SD
   access and no sound library use.

## Resource boundary

The [offline build and tests](../../../experiments/r01/README.md#reproduce-the-offline-checks)
use Pico SDK 2.1.1 and Arm GCC 12.2.1. Both builds use internal SRAM for
the DMA ring, generated tone and response. No PSRAM or SD dependency.
No flash, external memory or storage load was applied during sound.

| Build `2df27d82ab5b` | `size` text / BSS bytes | SRAM span through BSS | Evidence |
| --- | ---: | ---: | --- |
| RP2040 Cortex-M0+, Thumb, soft float | 25,156 / 67,120 | 95,600 B | Physical, 120 MHz, 28,672 B padded flash payload |
| RP2350 Cortex-M33, Thumb, FP + DSP, softfp | 19,660 / 66,452 | 86,660 B | Built only, SDK nominal 150 MHz, live role disabled |

The span includes alignment and copied code. Allow also a 4 KiB stack and
2 KiB minimum heap. The planned 8 MiB PSRAM bank is unused. Requalify timing,
pins and memory independently on that target. The RP2040 observation here
is the effect of moving this fixture into SRAM. It does not isolate a
specific cache miss or predict simultaneous rendering performance.
