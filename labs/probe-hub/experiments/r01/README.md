# R01 and R30 · Two speakers, two microphones

See [R01 with room music](../../docs/results/r01/README.md) and
[the R30 quiet-room follow-up](../../docs/results/r30/README.md). Both
assignments used this local fixture on 19 December 2026. Revision
`e6d8297` preserves the original implementation. The updated host checks
the R30 claim, dated window and both stop files. The firmware
has no wall clock. Leave the released workbench on the boards. No web route,
card, sound library, USB audio or mic-to-amp path participates.

## What ran

- The owner stopped the disconnected operator service, checked for competing USB
  and serial handles and checked the Zero's bench profile, pins, self-test and
  idle state. [rig.py](rig.py) checks the three full UIDs against the fixed
  registry, UART roles and the starting image before installation. It reuses
  the lab's guarded single-slot SWD loader at 1 MHz. Verification compares the
  installed payload with both ELF and UF2. Only A, B and C change.
- Jill confirmed the [isolated speaker pairs, wiring and supply](../../docs/bench-build.md#microphones-and-speakers).
  The charge port on the powered hub supplies the 5 V bench rail, including
  both MAX98357A VIN pins. A and the probe use the PC. All logic shares
  ground. Neither output terminal of either bridge connects to ground.
  GAIN and SD_MODE stay as fitted. No measured current, loaded voltage,
  absolute gain, speaker rating or acoustic calibration was available.
- B uses the [existing capture program](../transport.pio). On A and C one
  [PIO state machine](duplex.pio) emits both local clocks and shifts out
  identical left and right slots. A also samples its mic. GP18 is BCLK,
  GP19 WS, GP20 amp DIN on A/C, GP21 mic data on A/B. The mics select left.
  No shared audio data. GP4 on A signals start, GP5 on B and GP6 on C indicate
  ready, reusing the normal data line owners while TDM is off. Each board
  runs its own 48 kHz clock, 64 clocks per stereo frame. See the
  [MAX98357A serial interface](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX98357A-MAX98357B.pdf#page=16)
  and the [INMP441 timing reference](https://product.tdk.com/system/files/dam/doc/product/sw_piezo/mic/mems-mic/data_sheet/inmp441.pdf#page=10).
  The actual mic silicon is unconfirmed. No sample-perfect
  cross-board alignment is assumed.
- B meter, then A meter with silent DIN, then simultaneous zeros. The
  explicit mute and host loss tests used zeros too. The host can request
  **one** attended A or C level, starting at −72 dBFS peak, reviewed
  individually in 4 dB steps to at most −40 dBFS. The other amplifier gets
  zeros. No gain control or repeat loop in firmware. This ceiling was chosen
  before the first sound. It limits a digital sample to 1% of full scale.
  It establishes no continuous or safe power rating.

## Timing and stop behavior

| Local frame range, inclusive | Action |
| --- | --- |
| 0–5759 | Start I²S with zeros, allow 120 ms for startup |
| 5760–8639 | 60 ms pre-level and changing input check |
| 8640–16319 | 160 ms, 1 kHz or 1.2 kHz, 20 ms smoothstep in and out |
| 16320–17759 | 30 ms decay with zero data |
| 17760–20159 | 50 ms post-level, then release |

Only the two 7,680-sample test windows can leave the boards. All other
intervals produce counters. An RX DMA ring and the test buffers live in
internal SRAM. The host reads only after both clocks and playback stop,
checks length, CRC, peak and energy, then stores local PCM32 WAVs with
24 significant bits under the ignored, owner-only `.private/r01/` or `.private/r30/`.
A failed acquisition does not authorize another step.

The assigned operator watched chat and both permanent stop files
`/tmp/minimidi-r01-74bcbada63f7.stop` and `/tmp/minimidi-r30-80f4c69a61bb.stop`. SIGINT or SIGTERM to
[capture.py](capture.py) sets the current latch. Its local loop checks the latch,
expiry and board replies, sending `!` to all ports on release or failure.
The boards check peer levels, unexpected UART bytes, 50 ms without a host
pulse, 450 ms running time, missed input, empty TX FIFO and an input peak
of 1/8 scale. Pre-start has its own 400 ms limit. The hardware watchdog
runs at 150 ms. On release the TX queue drains at most five 32-bit slots
(about 52 µs). Empty pulls load zero from X. The state machine clocks out
zeros for 3 ms, then stops both clocks together and holds the outputs low.
A stop permanently ends this claim's trials. Restoration and verification
of silence remain available during handback.

## Quiet-room changes

The R30 build keeps the original build target name. Its UART identity is
`R30 idle` and it accepts only a duplicated four-character selector for a
tone. N selects 48 samples per period at 1 kHz. S selects 40 samples per
period at 1.2 kHz. The host checks the reported frequency of each peer.
A meter run returns 21 groups of peak, sum of squares and signed sum, each
over 960 samples. This separates initial offset from steady room levels.
The quiet report uses the same middle 100 ms and warning rule as R01.

## Reproduce the offline checks

Run from `labs/probe-hub` with the lab host dependencies plus NumPy, CMake,
Ninja, the Arm embedded toolchain and Pico SDK 2.1.1 at the pinned revision.
These commands do not connect to a board.

```sh
export PICO_SDK_PATH=/opt/pico-sdk
export PYTHONPATH=host:experiments
bash experiments/r01/build.sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=undefined,address \
    -no-pie -Ibuild/r30/pico experiments/r01/check.cpp -o build/r30/check
build/r30/check
python3 experiments/r01/test_host.py
python3 experiments/r01/summary.py docs/results/r01/measurements.log | \
    diff -u docs/results/r01/levels.csv -
python3 experiments/r01/summary.py docs/results/r30/measurements.log | \
    diff -u docs/results/r30/levels.csv -
python3 experiments/r01/summary.py docs/results/r30/measurements.log --silence | \
    diff -u docs/results/r30/silence.csv -
```

[check.cpp](check.cpp) interprets the assembled PIO instructions and checks
WS timing, data, empty pulls, fade symmetry and all nine peak limits.
The host tests use synthetic samples and fake UARTs. The CSV can be rebuilt
without recordings. Only on the private bench, adding `--private .private/r01` or `--private .private/r30` to the corresponding levels command
also checks every stored response against the board counters and spectrum.
The companion [phase check](phase.py) runs offline on the same host with
`python3 experiments/r01/phase.py .private/r01`. The [numerical results](../../docs/results/r01/phase.log)
are available without the private files.
Run `python3 experiments/r01/phase.py --quiet .private/r30` there to check
the [quiet phase results](../../docs/results/r30/phase.log).
