# Fixed R9 digital fixture for R109

**R109 update.** For the wired panel use the [measured settings](../r109/README.md).
The original flash build below missed cold deadlines and GP5 needs a later
sample on Alpha. The command for the tested variant is
`R109_PANEL=ON bash r120/arm.sh`.

R120 is **offline**. No R9 timing, USB stream, physical audio or electrical result
is implied. Read the primary BENCH, R9-NIGHT, latest R95 restrictions, panel
handback, STOP and SILENT before a separately assigned physical round. R109
owns its own admission, flash and restoration. Keep the known concert and
Delta worker revisions available. Never use a combined link study on the panel.

Build from `labs/audio-buffers` with the Pico SDK and Arm toolchain installed.

```sh
bash r120/arm.sh
g++ -std=c++17 -O3 r120/stations.cpp -o build/r120/stations
build/r120/stations 16000
```

Files are under `build/r120/arm`. The build reads R95's installed UID table
from 70a041285976 and the R104 I²C client from 2108a8d2c362. No enumeration.
All images boot idle, watch the foreground loop, and check the full expected
flash UID before allocation. No test initializes GP10–13, GP16–22, local
I²S, microphones, SD, downstream host, straps, LEDs or external RAM.
Native USB on A and C is CDC only. PIO1 and the data pins remain inactive
until an explicit arm. Only A with the load option enables GP2/3.

| Image | Target | Run console | Sends | Observes |
| --- | --- | --- | --- | --- |
| r9_weact/r120_A | P2 RP2350B | 32/33 or CDC | GP4 and GP8/9 clocks | GP4/5/6 |
| pico/r120_B | P1 RP2040 | 0/1 | GP6 | GP4/5/6 |
| pico/r120_C | P4 RP2040 | 0/1 or CDC | GP5 | GP4/5/6 |
| pico/r120_D | P3 RP2040 | 0/1 UART only | nothing | GP4 only |

**Keep R104 on D for the load trial.** D needs no change for that test.
The optional D image is an alternative passive witness, for a separate take
only. D's UF2 is checked offline against MM-RP2040-V1 at 0x10010000. Use
only the resident P3 application updater for every D change. No USB, ROM
or probe flash. D retains `id`, `update`, confirmation and `reboot`.

## A future take

1. Confirm idle identity with `id` (ready=1) on every loaded fixture. Use
   LF at 115200 baud. `ping X` echoes X. Use independent UART or CDC paths.
2. With no existing clocks, send `arm 101 16000` to B and C first, then A
   within 15 s. Arm D first only when explicitly using the passive image.
   The first argument is a fresh, common, increasing nonzero 32-bit take ID.
   The second is 16–120000 blocks. No autonomous rearm. The fixture fixes
   revision and epoch at 1 and boot tags at 1/2/3 for this closed test.
   New take on any reset, never authorize a restarted peer mid-take.
3. During a take use `abort` or `panic` to release locally. Stop A first
   to withdraw clocks. After the first complete block, 8 ms without progress
   releases each follower. Other normal console commands wait until idle
   in the sense that they must be sent again. No diagnostics stream during
   acquisition. `reboot` and A/B/C `bootsel` also release before reset.
4. After the duration plus 100 ms request `stats` separately. End states
   0 idle, 1 running, 2 complete, 3 abort, 4 no clock, 5 overrun, 6 unsafe
   copy, 7 PIO fault, 8 DMA busy (reset required). Inspect every receiver.
   A supplies two drain blocks beyond the scored range so followers finish.
   No block after the requested range is part of the proof.
5. Repeat with a new number and `arm 102 16000 load` **only on A**. With
   R104 installed on D, this adds a foreground, bounded 100 kHz I²C1 exchange
   every 32 ms, including HELLO then fresh paired notes, no audio. The other
   boards get `arm 102 16000`. Demand at least one valid answer after binding,
   all calls accepted, zero failures. A short disconnected-worker control
   must show failures while the other lanes keep passing. Use no physical
   rewiring. Retest withdrawal and restart on new takes. Restore prior tested
   builds and verify idle per R109.

## Score and release criteria

`fixture.hpp` generates a moving signed impulse, including the last sample,
per-lane dense 32-bit markers, distinct stereo and MIDI in each bridge
direction and a silent forbidden slot. B derives impulses from the received
note. C returns the received bypass after 3 blocks plus a wet cross-tap
after 11. The verifier derives the expected values separately. It checks
all frames, system tags, PCM, both event streams and quiet positions.
An absent writer is a failed lane even if all its received bits are zero.
The stats digest is a rolling comparison aid. It cannot replace per-block
checks. For run 101 at 16000 blocks expect A/B/C digests
`adc337bc / 1a030e1f / 0d07a796` at each receiver.

Require complete state, all requested counts, matching digests at each
receiver, zero bad, rejects, late, PIO flags and missed deadlines. First
failure reports the block, seen sequence and `Result` in wire.hpp (0 with
bad data means the decoded payload mismatched). Skew is the spread of
sequential DMA word counters, including polling time, **not** pin skew.
Report peak skew and backlog, target at most eight words of spread.
Use elapsed / (blocks − 1) for the observed average block time.
A clean tagged capture still does not establish analog margins.

At 120 MHz reserve ≤750 µs (90000 cycles) per 48-frame service including
render and transport, strictly <1000 µs (120000 cycles) including queue age.
Count service overruns and missed ages separately. Target maximum masked
copy <50 µs, no copy within the final 64 words (166.67 µs), no late publication.
Measure these on each chip under load. Keep ≥32 KiB unallocated runtime
headroom on A and ≥16 KiB on each RP2040 after stacks, buffers, heap and
workers. Do not equate an ELF size or host throughput with a board pass.

## Integration

Use [the map](MAP.md). `Bus<Role::A>` and peers in `pico.hpp` are static,
single-owner objects. Generate `r9.pio.h` as in CMakeLists.txt. Call `init()`
once at 120 MHz before clients can claim the same resources. Call
`arm(n, prime)` with three initial blocks and `poll(step)` frequently.
The first callback argument is the completed block number k. The next
three are stable snapshots in **A, B, C logical order**, followed by a
writable target for k+3. Begin, fill and seal it once per callback.
D only receives A, without a transmit pointer. Never retain these pointers.
Use `stop()` on local Panic or end and clear all downstream queues.
Use a fresh plan for each restart. No USB clock can control this service.

These are deliberately finite diagnostic runs, up to 120 seconds each.
Use a fresh run between them. Continuous shows beyond the limit require
a measured DMA rearm design. Allocate fixed PIO1 SM0 TX, SM1/2/3 GP4/5/6 RX,
DMA0–3, no IRQ, 9 PIO words on A or 11 on B/C. D uses only SM1, DMA1 and
5 words. The 8192-byte aligned rings split a 1536-byte block across wrap.
The transport instance occupies 40960 bytes on A/B/C and 16384 on D.
Leave PIO0 and DMA7 for the host, PIO2 and DMA8/IRQ1 for R97 if cleared.
