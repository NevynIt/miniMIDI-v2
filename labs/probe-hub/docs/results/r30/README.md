# R30 · Quiet-room follow-up

**Physical YD-RP2040 bench, 19 December 2026, 12:26–12:33 UTC.** Both
speakers produced a measurable response on both microphones with the music
off. Both completed the −56 dBFS step at 1 and 1.2 kHz without a warning.
Each triggered a second-harmonic warning at −52 dBFS on one mic. We stopped
each speaker immediately there, below the preset −40 dBFS ceiling.

**Working level for either speaker · −60 dBFS peak** for these short tones,
one step below the last unflagged level. Both mics cleared the 15 dB
detection threshold at that setting for both frequencies. Start near silence
on any separately authorized retest. These figures do not establish maximum
output, continuous power, SPL or a safe level for general program material.

## Five checks

### 1 · Quiet floor

With both amp inputs at zero, we made seven simultaneous meter runs plus
one solo run per mic. The [meter summary](silence.csv) uses the final 240 ms
of each run after a 180 ms startup allowance. Times in its columns are ms.
Medians below use only the seven paired runs. AC removes the mean in
each 20 ms window, which also attenuates low-frequency room sound.

| Mic | Raw RMS dBFS | AC RMS dBFS | AC range dBFS |
| --- | ---: | ---: | ---: |
| A | −80.28 | −86.86 | −89.27 to −84.11 |
| B | −80.72 | −84.35 | −84.56 to −83.53 |

These levels include mic and electrical noise. There was no ambient audio
transfer. Only the two 160 ms responses during each generated burst were
retained privately.

### 2 · Speaker A and the prior 2 kHz warning

At −56 dBFS, the 2 kHz component fell from the [R01](../r01/README.md)
values of −91.88 / −75.75 to **−115.01 / −105.97 dBFS** on A / B,
a drop of 23.13 / 30.22 dB. The shifted 1.2 kHz trial put its second
harmonic at 2.4 kHz, just 0.89 / 7.19 dB above local background. The
original warning did not repeat.

One 4 dB increase later, mic A flagged 2 kHz at −107.66 dBFS, 14.67 dB
above the neighboring bins and 23.72 dB below the 1 kHz tone. B measured
−107.55 dBFS, 41.46 dB below its much stronger fundamental. The flagged
line changed by 22 dB during the plateau. Treat the onset as uncertain.

### 3 · Speaker C and the prior 4 kHz warning

At −52 dBFS, the 4 kHz component fell from −101.39 / −91.47 to
**−118.72 / −110.95 dBFS**. That is a 17.33 / 19.48 dB reduction.
The 4 kHz line was only 5.79 / 4.59 dB above the local background.

This time mic B flagged **2 kHz** at −102.21 dBFS, 13.38 dB above the
background and 28.64 dB below the fundamental. A's corresponding line was
below its background. B's 2 kHz amplitude rose by 11.42 dB over the last
8 dB of drive. Its phase varied by 246° within the last burst, versus 3°
for the fundamental. The result warrants caution. Neither warning identifies
the speaker, amplifier, microphone or room as the cause. The stops ruled
out a same-level 1.2 kHz control at −52 on either speaker.

### 4 · Relative microphone levels

The [complete measurements](levels.csv) distinguish the tone from the
whole-window RMS. Here are the fundamental peaks at **−56 dBFS drive**.

| Source | Frequency | Mic A dBFS | Mic B dBFS | B minus A |
| --- | ---: | ---: | ---: | ---: |
| A | 1 kHz | −88.17 | −70.20 | +17.97 dB |
| A | 1.2 kHz | −88.88 | −86.61 | +2.27 dB |
| C | 1 kHz | −97.04 | −77.53 | +19.51 dB |
| C | 1.2 kHz | −98.36 | −76.70 | +21.66 dB |

A fixed 18 dB correction would overcompensate one path by nearly 16 dB.
Position, direction, frequency response and reflections remain confounded.
An equal reference field or a controlled physical swap would be needed to
isolate mic sensitivity. We left the wiring and geometry unchanged.

At −60 dBFS, C to A cleared the detection threshold narrowly, at 15.27 dB
and 15.35 dB above the local bins. The [phase check](phase.log) across
−72 through −56 shows a repeatable fundamental on all paths. The least
consistent amplitude was C to A at 1.2 kHz, with 2.83 dB gain scatter.
A's −68 dBFS 1 kHz burst also measured about 2 dB stronger than its −64
step at both mics. Avoid fitting a precise gain curve to these few steps.

### 5 · Startup transient

Both mics initially peaked between −24.89 and −24.24 dBFS, even in the
solo B meter test with both amplifiers idle. In the 20–40 ms window, the
squared mean accounted for 98.64–99.05% of the energy. This is consistent
with offset settling on clock start. The −27.92 dBFS peak seen on A in R01 **did not recur** in its original 120–180 ms window. All eight
A meter runs peaked at or below −57.04 dBFS there. Its cause remains open.
Discard at least the first 180 ms of mic data after clock start on this
fixture. Check the floor again if the clocking or mic module changes.

## Reproduction and handback

- [Fixture and offline tests](../../../experiments/r01/README.md) · [exclusive access](exclusive.txt)
  · [probe profile](probe.log) · [initial readback](baseline.log) · [installation](install.log).
  Build `68e1072b4e21` adds the shifted tone and 20 ms meter summaries.
  The registered lab harness and external supply were unchanged. There was
  no measurement of voltage, current or individual speaker ratings.
- [Run log](measurements.log) · The same R01 Hann analysis covers the middle
  100 ms. H1–H5 are peaks in dBFS. Margins are dB over neighboring bins.
  A warning requires H1 margin ≥15 dB, apparent H2–H5 above −30 dBc and
  at least one harmonic margin ≥12 dB. Review also stops on earlier signs
  of trouble. The ratio includes noise. Numerical mic review cannot certify
  audible distortion or rule out rattle. No human playback assessment.
- [Zero-only abort tests](idle.log) · Explicit mute ended all loops by
  200.851 ms and host heartbeat withdrawal by 192.728 ms from start, before
  the 3 ms silent tail. The three peers counted 20,160 frames each in
  420.001–420.004 ms per complete tone trial. Worst service gap 4 µs,
  backlog at most one frame. **22 bursts, 44 CRC-checked responses,
  337,920 mono samples, zero reported clips or lost frames**. Highest
  burst peak −62.21 dBFS. We checked each response against the board's
  peak and energy counters. No recordings or keys are in Git.
- RP2040 Cortex-M0+ Thumb soft float at 120 MHz, 28,672-byte flash payload,
  96,104-byte SRAM span through BSS. RP2350 Cortex-M33 Thumb softfp with
  DSP and FP built only at SDK nominal 150 MHz, 91,260-byte SRAM span
  through BSS. Both reserve a further 4 KiB stack and 2 KiB minimum heap.
  No PSRAM or SD use. No claims for concurrent loads.
- [After A](offA.log) · [after C](off.log) · [verified silent handback](handback.log).
  The last pre-tone and final zero checks measured −81.91 / −78.13 and
  −81.08 / −79.02 dBFS RMS in the 180–340 ms window. All PIO0 masks were
  zero and both DIN pins low before recovery. Verified each restored
  `01604f693d9d` payload twice, advancing heartbeats, GP18–20 outputs
  disabled, SWD deselected and UART bridges off. C saw both hubs, Studio,
  USB audio and APC. No new UART errors. Probe, registry, card and
  libraries unchanged. The operator service remains stopped.
