# R119 · Octave & Echo

[Play the comparison](https://ai.dweomyr.it/minimidi/dsp-vm/octave.html) · [Integration handoff](HANDOFF.md) · [Stem measurements](results/stems.csv)

**One five-second phrase, three independent parts.** Alpha plays the R99 Reed, kit and bell through APC Live. Bravo doubles just the Reed one octave higher. Charlie repeats the dry send on one side and answers on the other. The score starts with a kick, a D4 pickup at frame 28 and a hat at frame 47. D4, F4 and A4 arrive together at frame 96000.

Choose **Both**, **Jump to chord**, then **Play take**. Switch between **Drop return** and **Drop input**. Playback is opt-in. The comparison runs in the browser.

| Interrupted from 2.25 to 2.75 seconds | What survives | First sound after the gap |
|---|---|---|
| Bravo return | Reed, kit, bell and echo | Bravo rejoins the held chord at 2.75 s |
| Charlie return | Local parts and octave | The echo rejoins mid-tail at 2.75 s |
| Bravo input | The local chord continues | The next fresh F4 triggers the octave at 3.375 s |
| Charlie input | The dry send starts filling the delay again | First tap at 2.875 s, or 2.9375 s in the long room |
| Both returns | Alpha only | Both parts rejoin at 2.75 s |

**Recommendation.** Keep a healthy worker running through a missing return. Clear a worker on lost input to avoid a stuck gate or a stale tail. A reboot requires a fresh grant. A fader or solo affects monitoring while the send keeps running.

## Digital comparison

The full reference covers 240000 stereo frames at 48 kHz. Each 1 ms block has 48 frames. A's dry is held for three blocks. Source 100 lands in mix block 103 at the original offsets. The 144-frame wait is separate from the echo. There were 30 sampled attacks, nine doubled notes, three peak octave voices out of four, zero steals, zero clips and zero unexpected drops. Alpha uses unity master, overrides the Reed and bell pans for stereo separation and leaves its local X/Y returns off. Its protection threshold was never reached.

| Printed track | Peak PCM16 | RMS | CRC-32 of stereo PCM16LE |
|---|---:|---:|---|
| Alpha dry | 6124 | 1191.544 | `235da866` |
| Bravo · voice 64 | 3769 | 1058.758 | `96ca1741` |
| Charlie · send 96, wet 80 | 1467 | 314.498 | `ecb9d0db` |
| Full sum | 8195 | 1625.038 | `23a41d5d` |

- [measure.cpp](measure.cpp) checks every left and right sample against the post-gain stem sum. It independently derives both taps from dry, including signed truncation, checks the 500 missing blocks per selected lane, compares unaffected samples and repeats the clean take. Muting either worker matched setting its fader to zero. The low-level impulse and sweep tests also check both delay rings across wrap.
- [stems.csv](results/stems.csv) contains fourteen scenarios. Frame positions start at zero in the aligned phrase. Changed samples count individual channel values relative to the full reference. A zero-amplitude stem has first and last frame −1. A valid silent return after an input outage counts as present.
- [boundaries.cpp](boundaries.cpp) uses the pinned R120 signed vector and preserves the independent Bridge pair. It checks slot 12 requests and votes, a lost vote, reboots of B or C, stale packets, reapproval and Panic. [check.cpp](check.cpp) covers velocity, octave pitch, steals, owner sessions, sustain, release, loss generation, end-of-block events and corrupt headers.
- [stress.cpp](stress.cpp) simulates 120000 blocks. Four releases and four retriggers per block for 119600 blocks produced [478400 attacks](results/stress.txt). The final 400 blocks allow release and decay. Sixteen damaged returns on each lane exercise every DMA ring offset. Each fault removed only the affected stem. The run ended with zero samples and no steals.
- The browser runs both worker implementations and the same simulated R120 rings in C++ compiled to WASM. It caches the current take at unity return gains for solo and level changes. Room and fault changes rerun the transport. [parity.mjs](parity.mjs) verifies 56 signed PCM checks and byte-compares selected renders. The 12 MiB browser heap includes full recordings and does not apply to a board.

## Optional take · the missing drum tail

Charlie can use the same return for a different job. [Correction](correction.hpp) is a separate single-hit experiment with a copy of both public R98 banks on C. A plays the 16252-byte flash bank locally. A sends the same channel-10 note, timestamp, velocity and agreed tuning to C. C runs the two R99 interpolators and sends only the signed difference. A adds it at unity after alignment, before effects. The echo stays out of this comparison.

**All 256 restored hits matched the original PCM exactly.** [The table](results/tail.csv) covers eight drums × eight tuning factors × four velocities. Largest absolute correction was 6215. The difference can start before the shorter recording ends, so appending a suffix would lose the transition. A dropped correction gave exactly the local hit. For Crash at tuning 78/128, velocity 96 and attack at frame 47, flash ended at frame 3164 and the restored hit at 13473. Their checksums were `4a41198f` and `c2ae08da`. This trial uses an in-memory copy of the 64648-byte stage bank. No SD or physical storage performance is implied.

## Limits and replay

[Placement and admission](HANDOFF.md#placement) cover the linked images and the unmeasured 750 µs service budget. [Host timings](results/host.csv) are nanoseconds from one x86-64 Release run. Step times include validation, processing and sealing, excluding DMA and panel I/O. The last two rows isolate worker DSP. R22's [earlier measurements](../spread/README.md) used 32-frame FM jobs. R28 modelled placement with different processors and reverb. Neither establishes throughput for this 48-frame R9 path. Confirm worst case service, age, copy time, runtime SRAM and approval timing under full integration load before admission.

Use a shared miniMIDI clone with the pinned commits available. From `labs/dsp-vm` run the following offline checks.

```sh
bash r119/check.sh
bash r119/check.sh sanitize
bash r119/arm.sh
python3 r119/costs.py
bash r119/web.sh
node r119/parity.mjs
```

[prepare.sh](prepare.sh) extracts R120 `a651c54991da`, R117 `8824ebaa0cff`, APC Live `3e51dc1857a7`, mMedia `afd6c8664313` and score `81454abfb2fb`. [arm.sh](arm.sh) reads R95's archived ID list for the diagnostic only. It never enumerates boards. Rebuild the full gallery with `bash tools/web.sh` or refresh an already built lab with `python3 tools/web_assets.py`. Run `node r119/browser.cjs http://localhost:8101/` against the lab's actual listening address. The muted browser checks the PCM handed to playback independently of the visible meters. It inserts an additional zero-gain sink.

R119 was entirely offline. Board execution, real clock skew, physical dropout and live multi-board control timing remain unmeasured.
