# R120 · Fixed R9 lanes

[Play the two-second rehearsal](https://ai.dweomyr.it/minimidi/audio-buffers/?v=R120#r120) · [Wire map and consumer calls](MAP.md) · [Panel handoff and pass criteria](PANEL.md) · [Offline results](results/offline.txt)

**Ready for a separately assigned R109.** Alpha clocks the rack. GP4 belongs
to A, GP5 to C, GP6 to B. Delta has no transmitter. Keep the R104 worker on
Delta for the GP2/3 trial. The passive D image is an alternative witness.
This work used only digital fixtures, cross-links, simulations and a muted
browser. R95's unresolved local audio, host and card branches remain disabled
in every panel image. No device was opened, flashed or measured.

## Which files to take

| Consumer | Source | First check |
| --- | --- | --- |
| R109 | [Panel](PANEL.md), `arm.sh`, `panel.cpp`, `fixture.hpp`, `load.hpp` | On a fresh take compare A/B/C digests on each receiver, then repeat with R104 traffic |
| R119 and R123 | `wire.hpp`, `control.hpp`, `adapter.hpp`, optional `reverse.hpp` | A100 sample 47 reaches both workers at offset 47 and returns in block 103 |
| R122 and R127 | The same three portable headers plus optional `drift.hpp` | A↔C bridge slots 6/7 and computer MIDI 11 use the transmission number |
| All physical integrations | `pico.hpp`, `ring.hpp`, `r9.pio`, `wire.hpp` | Reserve PIO1 and poll the completed 48-frame snapshots. Fill the supplied target once |

The wire/API landed at `35957d078a68`, followed by linked fixtures at
`0b6fed5022ea` on `labs/audio-buffers`. The latter contains both.
Use the final handoff for optional adapters, test scripts and the rehearsal.
Each board needs only its local state. No OS, browser or PSRAM is required.

## Why this schedule

R02 measured 62 late transmissions under load at +1 on 32-frame blocks.
+2 gave the worker an extra block and matched all reference frames. Apply
the same separation here at 48 frames. While block 101 is in flight, the
last stable snapshot is 100. Place its return in 103. A rack hop therefore
costs 144 frames or 3 ms, before effect delay or endpoint buffering. A may
align dry locally or play it immediately. USB clients follow the rack clock.
R37's B/C pin order is reversed on R9. R81's shared-wire handoffs have no
role in these three fixed-writer lanes.

The physical layer reuses the leader, follower and listener programs from
Probe Hub's `experiments/transport.pio` at `7abeff1`. Every 256-bit frame
takes 2,500 system cycles at 120 MHz. The listener waits two extra cycles
after seeing BCLK high. The offline pin model executes all four assembled
images with ideal FIFOs, fixed input synchronizers and exact local clocks.
It recovered 24,576 bits per wire and caught an injected six-cycle data
delay. Electrical margins, phase, resets on real silicon and simultaneous
I²C traffic need R109.

A lane uses a finite, decrementing DMA count on both families. The 120 s
limit includes 120,000 scored blocks with four more blocks of DMA capacity.
The full count is 46,081,536 words, within RP2350's normal 28-bit field.
An all-ones count would select endless mode on RP2350 and break position
accounting. A 2,048-word ring holds five complete 384-word blocks plus
128 words. Block starts visit 16 positions over three laps. Split both
copies at wrap. Retire a missed publication by number and check instead of
moving the timeline, replaying the old block or retiming the other lanes.

## What passed offline

- **Native stations.** The same callbacks that link on the boards ran for
  both 16,000 blocks (eight bars at 120 BPM) and 120,000 blocks. All
  5,760,000 frames per lane in the long run passed at A, B and C. D
  independently scored A. The 16-bit position wrapped repeatedly. One
  intentionally skipped C publication failed exactly once on each of
  A/B/C. Reusing the same storage on a new run passed.
- **Signed audio and control.** The [binary vector](results/signed.bin)
  contains two 1,536-byte blocks, A100 then C103. All 12,288 one-bit
  changes to A100 were rejected. A correctly rechecked nonzero slot 15
  and B's forbidden bridge/MIDI slots were rejected too. The tests cover
  stale boot, run, graph, frame and epoch, Panic latching, explicit new
  Play, ordered burst spill and a missing worker input.
- **Bridge.** Signed impulses and same-pitch events with distinct sessions
  cross in both directions. Straight, swap, isolated left/right and
  half-sum passed. Muting audio preserves a valid MIDI release. An invalid
  MIDI substream leaves valid audio intact. A sender with a new boot
  number stays excluded until an explicit controller rebind.
- **Music.** The browser and native C++ use the same R97 digital source.
  The two-second arrangement skips its initial 48 silent samples, plays a
  half-second excerpt, leaves space, then starts the returning band at
  frame 576,000. The octave and 125 ms cross-channel tap are test workers.
  A 24,012-byte optional effect stores 12,000 mono samples, then emits
  the reverse on Charlie's Aux from frame 564,000 through 575,999.
  A separate off-grid test removes one capture block and confirms the
  incomplete hit stays silent.
- **Loss.** A 375 ms wet-only dropout leaves both bridges, dry, octave
  and reverse unchanged. A whole late C block costs exactly 48 frames on
  C's active streams. A restart at 875 ms clears the stored hit. It
  excludes 250 blocks until an approved generation at 1,125 ms. The two
  directions and four fault cases are checked against [56 channel
  fingerprints](results/listen.txt). The columns are case, rejected C
  blocks, missing echo blocks, available reverse blocks, then left/right
  hashes for mix, dry, octave, echo, reverse, A→C and C→A.
- **Browser.** Muted Chromium checked actual stereo buffers, solo, swap,
  no autoplay, immediate mute, shared preferences, all 14 previews and
  keyboard navigation on the hosted and standalone pages.

### Clock experiment

`Elastic` occupies 1,560 bytes per direction including counters. Prime with
192 stereo frames (4 ms) of the current session and use one owner per
queue. On disconnect, Panic or queue failure flush affected queues, retire
the session and prime again. A failed read supplies zeros. Keep independent
queues for capture and playback. In the model each host ticks independently
of TDM. Capture chooses 47, 48 or 49 frames now. Playback honors each
requested packet size four polls later. Each direction checks a distinct
left and right sample sequence. Nothing alters the 48-frame TDM blocks.

| Host rate offset | First fixed-packet fault | Adaptive playback fill | Adaptive capture fill |
| --- | ---: | ---: | ---: |
| −600 ppm | 5.835 s | 92–192 | 192–296 |
| −300 ppm | 11.668 s | 92–192 | 192–296 |
| −100 ppm | 35.002 s | 92–192 | 192–296 |
| 0 ppm | none | 144–192 | 192–240 |
| +100 ppm | 45.000 s | 144–292 | 89–240 |
| +300 ppm | 15.000 s | 144–292 | 89–240 |
| +600 ppm | 7.500 s | 144–292 | 89–240 |

Each adaptive case passed 120 seconds with a capacity of 384 frames.
The fixed control and its failure time depend on the chosen initial phase.
R127/R122 still need to measure real host feedback behavior, packet
limits, latency, simultaneous clients and stops. A fixed-size endpoint
cannot use this packet policy unchanged.

### Resource admission

`budget.sh` extracts APC Live R101 at `f451881676b5` into scratch. Its
link-only ELF retains R96, R97, the whole A station, R104 client, bus and
two bridge queues together. The test symbol is deliberately uncalled.
This measures static cost. It produces no combined UF2 and grants no
permission to enable those pins. Runtime allocation, scheduling, IRQ
interaction, actual CPU time and per-core stack peaks remain unmeasured.

| Function | PIO · SM | Instructions used / available | DMA | CPU service |
| --- | --- | ---: | --- | --- |
| R96 host if cleared | 0 · 0–2 | 32 / 32 | 7 | Host polling and existing host timing |
| R120 Alpha | 1 · 0–3 | 9 / 32 | 0–3 | Poll, no new IRQ |
| R120 Bravo or Charlie | 1 · 0–3 | 11 / 32 | 0–3 | Poll, no new IRQ |
| R120 optional Delta witness | 1 · 1 | 5 / 32 | 1 | Poll, no TX |
| R97 local output if cleared | 2 · 0 | 22 / 32 | 8 | Core 1 shared DMA IRQ1 |

The combined ELF leaves 232,428 bytes between the linker end and stack
limit, counting SRAM alignment holes. The four isolated fixtures leave
471,968 / 211,672 / 209,104 / 236,248 bytes on A/B/C/D. Require at least
32 KiB unallocated on A and 16 KiB per RP2040 **after** real runtime
needs. Target ≤750 µs of service per millisecond and <50 µs masked copy.
Reject a deadline age ≥1,000 µs, a late publication, any PIO error or
any bad block. Record actual service, age, copy, skew and workload under
GP2/3 load. The mere presence of spare SRAM cannot establish a CPU pass.

## Reproduce

From `labs/audio-buffers`, using Pico SDK `bddd20f928ce`, Arm GCC
12.2.1, the pinned local R101 USB source caches, Emscripten and Node.

```sh
bash r120/check.sh
PATH=/opt/emsdk/upstream/emscripten:$PATH sh build-web.sh
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python -B tests/browser.py
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python -B tests/sound_browser.py
```

The two browser checks use the existing read-only lab server on port 8104.
`check.sh` builds locally without a service. It runs the native codec,
stations, endpoints, clock and music tests under ASan/UBSan, repeats long
takes optimized, links four fixtures, checks the Delta slot, runs the
compiled PIO model, measures the combined ELF and compares WebAssembly
against native audio. The standalone page is `build/Switchback.html`.
