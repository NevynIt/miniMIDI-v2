# R72 · A third board watches the handoff

[Open the physical replay](https://ai.dweomyr.it/minimidi/audio-buffers/#r72) · [Raw digital records](results/rotations.tar.xz) · [Measurements](results/measurements.json) · [Handbacks](results/handback.txt)

**Keep one writer on each physical net.** A frame number checked before every payload stopped the one-frame-late writer. Sixteen blank bits gave a positive **level** gap in all six directions on this harness. Eight sometimes gave several crossings. A digital input cannot certify when a driver went high impedance. R39 remains deferred.

Try **8 bits** with C observing A / B. A's line falls, crosses back up as B rises, then falls again. Select **16 bits** and compare the same change. The table opens the worst observed crossing for each direction, or an ambiguous example if a minimum would be misleading. The slider covers all 32,000 observer samples. **See A start one bit late** and **Check the same word after the fix** compare two real captures at frame 32766, bit 128.

## What was connected

All three YD-RP2040 boards ran one SRAM binary per revision, with the role selected by straps and verified flash UID. The observer never multiplexed a data output. A alone generated GP8 BCLK and GP9 frame sync, including when A watched the other two. GP4, GP5 and GP6 stayed on three separate nets. No new wiring, audio, microphone, SD, USB storage transfer or isolated board was used.

| Observer | Two senders, both orders | Input pins | Clock source |
|---|---|---|---|
| C | A / B | GP4, GP5 | A |
| B | A / C | GP4, GP6 | A |
| A | B / C | GP5, GP6 | A |

In each timing pattern X sends the first half and Y the second. Bit 128 changes X → Y, bit 0 changes Y → X. A 12-frame capture has 12 internal boundaries and 11 wraps. Both orders and both loads give 46 events per direction and pattern, including 22 wraps. For the numbered control, X sends the number and takes word 4 from Y at frame 32768. This is the two-writer projection from [R71](../r71/README.md) with the actual [R67 queue](../r67/permit.hpp) and archived R37 payload. Vote and commit failures are injected at the queue boundary. [R67](../r67/README.md) tested the actual dedicated-wire exchange. There is no third payload, live vote network, audio monitor or fault concealment in this fixture.

## Physical findings

The [archive](results/rotations.tar.xz) retains 432 physical shots across four revisions. The final image ran 258 shots. Two complete 108-shot matrices cover all six orders and 18 profiles with and without extra SRAM traffic. Another 24 shots cover halt, reset and recovery. The last 18 repeat the C-to-A cases with the same session numbers. All 704,028 bit positions matched the expected local direction masks, including deliberately unsafe controls on separate wires. All 305,161 compared driven samples matched the native queues.

| Experiment | Observation on the revised image |
|---|---|
| Y skips the first FS, no check or one number every fourth frame | Each flight had 32 common enabled bit positions. Eleven carried opposing values at the observer. At frame 32768 bit 133, X sent 0, Y sent 1. |
| Same late start, exact number each frame | X alone at bit 133. Y parked before its first payload. Its 12 words were unavailable for 250 µs. |
| Aligned owners | The two word assignments crossed over on schedule. No missing or extra writer. |
| Withhold a vote or the commit | Both assignments expired. Ten frames lost two 32-bit words each, 640 payload bits. |
| Missing, repeated or corrupted sync | Both payloads absent for ten frames. The missing-number case also withheld 32 sync bits. Later valid numbers did not restart Y. |
| DMA starvation | Y's last enabled position was frame 32768 bit 87. The complete PCM16 half got out. Eight auxiliary bits and nine subsequent words were missing. |
| Clock stopped high and low | Y reached bit 128. Both transmitters parked with at least 24,972 final direction reads idle. The stopped frame has no valid sample-rate estimate. |
| SWD halt during good or missing sync | A non-clock sender was held for the flight. Its CPU halt bit was set before and after the trigger. Autonomous queues and the clock monitor still worked. |
| Watchdog reset after the stop | The pad enable was clear before halt, while halted and after reset. Six resets included all three boards. The flash identity and silent image were verified before a fresh RAM load and six aligned rejoins. No continuous measurement through the reset transient. |

**Numbers and timing.** PIO0 SM0 takes GP4…9 in one IN instruction. Five six-bit slices per word, oldest at bit 24, give 6,400 little-endian words in 25,600 bytes. GP7 is ignored. The measured rate relative to A's nominal 48 kHz FS is the span of 11 complete periods after the trigger. Across 228 uninterrupted shots the estimate was 120.000000–120.004364 MS/s. A shares its oscillator with its own clock generator. This measurement is relative, with a 4,363.64 Hz step per counted sample over those 11 periods. There is no independently calibrated time standard here.

The first BCLK low reached 11 samples. Later periods occupied 8…11 ticks, with the short intervals checked against FS spacing and the accumulated phase residual. A receiver can move one synchronized edge by one sample. We kept the stricter R71 synthetic check. Full DMA counts and addresses, completion chain, FIFO flags, FNV data checks, all clock edges and both local direction records were checked. No dropped samples were detected in 8,256,000 observer samples on the final image. The largest absolute phase residual was 1.9688 samples. An isolated one-tick loss that fits inside jitter cannot be ruled out. The [offline tests](check.py) corrupt real captures and check rejection, including a removed BCLK cycle and a spurious threshold crossing.

The independent sender traces are PIO1 DBG_PADOE reads with local clock mirrors. Local enables are compared by bit number, excluding the trigger bit. The script compares the expected firmware queue with both local enables and samples on driven pins nine observer ticks after the falling edge. A match tests only this sampling phase. The two local traces cannot be subtracted to measure a time interval.

## Minimum pin-level separation

These measurements use a known final state for eight bits against the opposite weak pull on all three YDs. Normal ends high against pulldowns, inverted ends low against pullups. Alternating changes interior data and ends high. The signed value is the new level crossing minus the old one in the same capture. A negative value means simultaneous **levels** on distinct wires. It does not show simultaneous electrical drive. Each number below is in ns at 120 MHz with ±16.67 ns sampling uncertainty, one tick per endpoint. Thresholds, wire charge, loading and pad timing are outside this bound. Parentheses count ambiguous events out of 46. No minimum is given for an incomplete direction.

| Direction | 0 bits | 8 bits | 16 bits | 32 bits | 32 inverted | 32 alternating |
|---|---:|---:|---:|---:|---:|---:|
| A → B | -691.667 | open (24) | 683.333 | 1991.667 | 2191.667 | 2000.000 |
| B → A | -716.667 | open (46) | 608.333 | 1916.667 | 2158.333 | 1925.000 |
| A → C | -616.667 | open (29) | 683.333 | 2066.667 | 2191.667 | 1991.667 |
| C → A | -616.667 | open (10) | 683.333 | 1991.667 | 2191.667 | 1991.667 |
| B → C | -683.333 | open (46) | 658.333 | 2033.333 | 2191.667 | 2000.000 |
| C → B | -616.667 | open (46) | 700.000 | 2000.000 | 2191.667 | 2000.000 |

Eight bits left 201 of 276 transitions unresolved. The smallest 16-bit level gap was 608.333 ns on B → A, with a sampling-only lower bound of 591.667 ns. See `final-reverse/71CB09g16`, frame 32768, bit 128. The reversed bias changed the settling time even with the same 32 blank bits.

One frame is 256 bits on the MCU lane, 12.288 Mbit/s at 48 kHz. Two guards of 0, 8, 16 or 32 bits leave 256, 240, 224 or 192 active test bits per frame. A separate 32-bit number on that same lane would cost another 12.5%. The control projection uses 32 number bits and 64 payload bits with the other 160 positions unused. These patterns vary the time between writers. Keep the dedicated Base number and exclusive MCU lanes for integration. The planned codec lane needs its own continuous clocks and framing.

## What failed and what changed

1. **Pilot, revision 8e877a8.** Three early status records on C reported 3021, 3029 or 3047 bytes instead of 25,600. DMA 0 could appear empty just before DMA 1 triggered it, then DMA 1 appeared done. Reading the trigger first, waiting for DMA idle and checking the final write address removed the race. All three are kept as rejected records. The long first low and the physical lag of the first data transition also invalidated the original synthetic timing assumptions. The physical search checks a stable sentinel at +9 ticks, then finds the actual crossing without moving it.
2. **Initial matrix, ca55fa1.** With C as X, B watching and A reading GP6, A sent bits 129…160 in place of 128…159 once. In another flight it dropped the pre-expiry second word. The 18-shot repeat also lost all of A's words once. These were queue mismatches despite complete traces.
3. **Input phase only, 5b8c41b.** Sampling C's header at A one tick later followed the successful R67 receive adjustment. Two of 18 focused runs still shifted the first word. The extra sample delay alone did not solve it.
4. **Revised, 66fed43.** The comparator and count fetch reach the first high wait eight ticks after accepting the final header fall. A late observation can miss bit 32's high. Spending five more ticks in the blank word and counting six whole waits from bit 33 instead of seven from bit 32 keeps bit 40 fixed. The change is applied when loading the numbered PIO program in [the common firmware](../r71/bench.cpp). The two exported labels in [R67's PIO](../r67/guard.pio) do not change R67's instructions. Replaying 2,736 measured clock windows with the old wait missed the intended high 3 times at delay 2 and 8 times at delay 3. The revised wait missed zero at either phase. The timing model uses the observer's BCLK, so it shows a mechanism compatible with the failure without identifying the sender's internal sampling instant.

The final RP2040 SRAM binary SHA-256 is `126a0395faa2ac589b0d025cf2cbc4a3b0e3c086ad49f9fd56b89f070ac1bd77`. Text, data and BSS use 26,396 / 176 / 27,496 bytes. The RP2350 Arm build linked at 23,640 / 132 / 27,032 bytes and did not run on hardware. The observer writes 96 MB/s to internal SRAM for 266.67 µs. In loaded trials DMA 7 on every board copies a fixed 32-bit word between SRAM locations every 16 system cycles, a requested 30 MB/s of reads and 30 MB/s of writes. This tests bus contention without modelling a particular DSP or storage workload. The capture still has to meet its per-word deadlines. The image retains the 2.5 s watchdog, 3.5 s arm timeout and 240 s maximum SRAM lifetime.

## Follow-up wiring for Jill

No jumper was needed for these six directions. A later command-timing test could add **two short jumpers** on the existing common ground. With power off and C's GP10 confirmed free, connect YD A GP7 (p10) to YD C GP7 (p10), and YD B GP7 (p10) to YD C GP10 (p14). Leave GP4/5/6 separate. This is a proposed change to the installed GP7 input-only arrangement. It needs a new, bounded test program mirroring the two planned enable commands on the senders and sampling GP4…10 together on C. Only C receives at GP10. A GP10 belongs to the SD card. The present firmware does not drive those jumpers.

Such markers would compare command timing and retained voltage on one time base. They cannot establish actual pad turn-off. For R39 require a default-off independent one-hot interlock, measured enable and disable times at the intended electrical load and positive worst-case separation including propagation, skew, thresholds and faults. Do not join the outputs on the present bench.

## Reproduce

From `labs/audio-buffers`, with Pico SDK and Arm tools installed, the following commands are offline. The native producer needs the pinned R37 and R38 Git objects. The final browser check uses the running read-only lab service.

```sh
bash r71/check.sh
python3 -B r72/analyze.py
python3 -B r72/check.py
python3 -B host/site.py
/opt/browser-venv/bin/python -Bu r72/browser.py
```

[Archive packer](pack.py) · [Rotation runner](matrix.sh) · [Targeted return](return.sh) · [Halt and reset](interruptions.py) · [Rechecks](verify.sh)

Each archive folder contains a manifest and files A, B and C. Only the observer file holds simultaneous pin samples. The other two hold local direction bytes. The folder name starts with 71 for the reused capture protocol, followed by observer, X, two session digits and profile. Unpack a saved example and run `python3 -B r71/decode.py FOLDER`. A status of inconclusive exits 2. [analyze.py](analyze.py) adds native queue comparisons and loss checks. [traces.json](results/traces.json) holds gzipped, base64-encoded unpacked samples for the browser. The browser test checks capture selection, frame wrap, zoom, panning, comparison jumps, all table cells and both downloads.

For a new physical session Jill must first assign the rig and round. These scripts guard the original R72 claim. The final pass used `r71/run.py` with the 18 cases listed in [verify.sh](verify.sh), forward and reversed. The loaded matrix used [matrix.sh](matrix.sh) with `--load`. The first loaded sync-forward batch used the input-phase-only build and is archived as `later-traffic`. It was rerun on the revised image as `loaded-forward`. Two [interruption series](interruptions.py) bracket the reset tests with register samples. [return.sh](return.sh) repeats the original C-to-A sessions. The raw archive SHA-256 is `0b7e2273bfdc270afca78f4e1e4236e1b901caf3925c72cdd582bee241938947`.

## Verified silent release

At 19:08:06 UTC on 20 December 2026 the original `01604f693d9d` workbench images matched all 49,152 flash bytes on each YD. All three heartbeats advanced. Both PIO blocks and GP18–20 were idle. Separate SWD reads confirmed pad output enables clear on GP4–9 on A, B and C. C had six mounts. Probe E6625887D3712437 was deselected at epoch 7257 with all bridges off.

Cumulative probe UART errors rose from 4/32/16 to 6/47/32 across the sessions. Overflow counters stayed at 13/1/0. In the last full reverse pass, errors rose from 6/44/29 to 6/47/31 before return to flash. They stayed there through that reboot. In the last focused pass the C counter rose by one before reboot. The cause remains open. All expected UART responses and the independent final SRAM checksums were verified. The three early pilot status records remain rejected.
