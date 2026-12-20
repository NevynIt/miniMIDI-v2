# R67 · Who drives bit 133?

[Live replay](https://ai.dweomyr.it/minimidi/audio-buffers/#r67) · [Raw digital captures](results/captures.tar.xz) · [Measurements](results/summary.json) · [Silent handback](results/handback.txt) · [R37 lane](../r37/README.md)

**Use a finite lease, positive votes from every participant and a fresh number before each frame’s payload. Keep one physical driver per net. R39 stays deferred.** A lost message may cost a word. It must never extend the previous permission. The three YD-RP2040 boards tested this on 20 December 2026, with A on GP4, B on GP5 and C on GP6, all separate. Only A supplied GP8 BCLK and GP9 frame sync. No cable changes, common data connection, speaker playback or microphone input.

The final firmware ran **three passes of 33 trials each**. Each pass comprised two fresh loads of the SRAM experiment. Across 84 exact-frame trials, the decoder scored **231,477 bit positions, zero wrong writers and zero multiple writers**. The other 15 trials cover the dedicated control, three deliberately failing schemes and pad-status repeats. The decoder also checked received payload bits on all three YDs. At 1,566 transitions between different writers, the smallest apparent gap was **2.624512 µs**. Subtracting one local sample bin on each side gave a minimum of 2.583822 µs across the set. This estimate cannot clear a shared circuit.

## The failure and the fix

Open **Every fourth frame**, then **Every frame**. Both begin with a positive vote from each board. After training, B’s transmitter skips the first frame marker. The independent listeners still receive the entire burst. At frame 32768, bit 133, R37 channel 8 now belongs to A. B still has the preceding frame in its queue.

| Test on the YDs | Bit positions with multiple enabled outputs | Opposing values seen by all three receivers | What happened at bit 133 |
|---|---:|---:|---|
| Dedicated 16-channel control, separate active outputs | 11,008 of 11,008 | 3,922 | A, B and C actively drive their own nets |
| R38 missed frame, 43 scored frames | 304 | 181 | A sends 0, B sends 1 |
| A number every fourth frame after training | 32 | 11 | A sends 0, B sends 1 |
| Repeat a group number for four frames | 32 | 11 | A sends 0, B sends 1 |
| Exact number every frame with the same slip | 0 | 0 | A alone sends 0 |
| Fresh alignment and new votes | 0 | 0 | A alone sends 0, B plays in word 2 |

The first two rows use R38’s unmodified 16-channel windows. The remaining rows use a **12-frame projection** around the same handover. Counts have different denominators. In the periodic test, the last training number was 32765. The next is 32769. B can drive word 4 from frame 32767 during frame 32768 before learning of its error. The second periodic control puts the same number on the wire four times. It also fails. With exact numbering B sees 32767 when it expects 32766, and parks before its first payload. A’s word is 0x133a4100 at the handover. In both periodic tests B simultaneously sends 0x25fd0000 on GP5. The first 16 bits of both words preserve the original R37 witness.

## How to change owner

1. **Expire first.** Map 1 already ends at the exclusive frame 32768. Its finite queue cannot continue through a failed vote. Neither the old nor the new owner has authority to extend it. Map 2 covers frames 32768 through 32777 for this experiment. At each owner change the prior pulse has ended and at least one full word is blank. The same applies across frame wrap.
2. **Find the frame.** On dedicated wires, A sends self-identifying records numbered 32654 through 32765. All boards, including A, listen. The record contains the session and absolute frame, type, sender, map version, switch frame, exclusive end, R37 ownership mask and check word. The first two consecutive valid numbers establish a position. Every subsequent number is checked. In the late-start trial B’s receive state machines genuinely skipped a frame. B read 32655 and 32656, sent its vote on time and played in phase. The acquisition window closes eight frames before voting. A later listener must train again.
3. **Vote for exactly one assignment.** At 32686, A, B and C each send a positive vote on their own wire. A and B exchange words. C’s unchanged position still needs a new lease. All three decode all votes, including their own. At 32702 A decides whether it may commit. Silence, a wrong identity, a late reply, a different switch frame or a different version cannot fill the missing bit in the vote mask.
4. **Commit once.** A emits the final record at 32734 only after a unanimous decision. Each receiver also requires its own intact alignment and complete vote mask. A missing commit leaves that receiver’s new words blank. UART selects the fault and starts the phases. It supplies no approvals. One additional test loses sync locally at B on the frame immediately after its ACK. B stays out even though A and C receive all the votes.
5. **Validate before driving.** A, the only clock and number source, stages a finite local queue. B and C compare the entire first 32 bits of GP4 against the next expected session and frame in PIO. A mismatch spends the rest of the queue. No interrupt, software handler or DMA refill can unpark it. The negative tests omit the number, repeat 32767 or flip a session bit at the switch. A suppresses its own payload from the injected fault onward. B and C make their own decision from the wire. Later good numbers alone do not revive the grant.

[Protocol and pulse packing](permit.hpp) · [PIO](guard.pio) · [Firmware](bench.cpp) · [Bench runner](bench.py)

**Scope of the proof.** The control packets crossed GP4/5/6 using the dedicated serializer. It lasts 112 frames, 2.333 ms of clock time, or 3,584 bytes per wire. The firmware stops clocks and the host verifies release before starting the 12-frame data flight (250 µs). Thus this measures bounded bursts. It does not measure continuous in-band negotiation or wall-clock recovery. The leader knows which fault it injects. There is no independent check of a faulty leader. Single-receiver commit loss and post-vote receive loss are local discards of a physically observed packet. The 8-bit session and 16-bit frame fields never wrap within a run. Reboot starts a separate experiment. Production needs a fresh session across resets, a wrap rule and a way to acquire sync without any existing grant.

## Faults and audio

| Injection | Observed outcome in the data flight |
|---|---|
| Omit A, B or C, delay B to 32710, vote for version 1 or for 32769 | No commit. All three payload words blank from 32768. |
| Withhold the final commit despite three votes | All old rights expire. Ten missing dry and ten missing return samples, 208.33 µs per stream. |
| Only A, B or C misses the final | Only that new word stays quiet. Missing B loses ten dry samples, missing C loses ten return samples. A’s sync continues. |
| B loses sync just after voting, or misses first FS with exact check | No B payload for all twelve frames, 250 µs. C’s return continues. |
| Missing, stale or damaged number during data | All three payloads absent for the last ten frames. Both follower queues still contain data. |
| B runs out of pairs after bit 87 of 32768 | The 16-bit dry half is complete. Eight auxiliary bits and nine subsequent 32-bit words are absent. A refill after RX word 20 cannot restart playback. |
| Halt B with SWD during good and missing sync | DHCSR reports halted before and after the DMA trigger. The finite good queue plays and releases. A missed number parks the output with data remaining. |
| Stop the clock at bit 128 of the first frame, high or low | B’s active pulse ends. After two or three enabled bins, all outputs stay released for at least the final 14,000 reads per board. |
| Restart the paused clock while data is queued | B’s last pulse has expired before the next rising edge. B has 164 DMA words left and produces no later output. The interrupted bit has no valid received value. |
| Reset B by watchdog after the clock stop | GP5 output enable is clear before halt, while halted and after reset. SWD cannot resolve a transient during reset. |
| Request another arm without a grant, then train afresh | A, B and C reject the arm. With new session, alignment and votes, all 12 frames play correctly. |

Audio gaps count **unavailable PCM positions**, including legitimately zero samples, from the direction masks and received words. C’s return is the recorded R37 echo. There was no acoustic test, listener concealment or live effect recomputation. Lost samples do not move the remaining timeline.

## Release and measurement

The [recorder](bench.cpp) DMAs the low byte of PIO1 DBG_PADOE on each board. Bits 4..6 contain local output directions. Bits 2 and 3 mirror BCLK and FS inside PIO without changing the GP2/GP3 mux. The local falling edges define bit bins. The first trigger bit is unscored. The legacy fixture excludes one entire primer frame. A separate repeat reads GPIO STATUS bits 15..8 to compare OEFROMPERI and OETOPAD. Free wires can retain charge. Counts of active drivers use directions, independently of levels. The decoder compares the active bits with R37 from each of three receivers. It checks clock counts, FS markers, control records, late DMA counts, CPU state and final release. A stopped clock has a final incomplete bit. Its direction is counted but its value is not scored.

- With a 120 MHz system clock, OE is asserted for five ticks, **41.67 ns** by construction. The WAIT instruction deasserts it on entry even when stalled. No data fetch can block mid-pulse. Empty shift registers park. The clock monitor in PIO0 also counts consecutive high or low polls. After 16 failed edge polls (about 0.27 µs), a second push directs DMA 8 to inject a park jump into the transmitter. This prevents a resumed clock from draining a stale queue. DMA latency is unbounded by this measurement. The short pulse expires independently of that DMA.
- One 32-bit guard occupies **2.60417 µs** at 12.288 MHz. The sampled gap from the last driven bit to the next writer uses each local bit length as a scale. For a separation of d bits, use (d − end fraction of old pulse + start fraction of new pulse) × 81.3802 ns. The sensitivity column subtracts one bin from each board. It excludes probe loading, pad transitions, cross-board phase and wiring delay. The two traces use different time bases.
- **R39 remains deferred.** The independent PIO monitor still relies on the transmitting chip, clock, configuration and working DMA. The next circuit test needs default-off one-hot exclusion independent of those components and a common time base at the actual load. Measure both driver transitions under clock loss, reset, skew and recovery. Positive worst-case separation must remain after switching and instrument uncertainty. Keep all data nets separate meanwhile.

## Budget and integration

The [planned Base transport](../../../docs/firmware-research/08-tdm-peer-transport.md) supplies clocks. At 48 kHz one frame spans 20.833 µs and 256 bits on each MCU lane. The test takes the assignment of R37 channels 10, 8 and 3 for MCU words 2, 4 and 6 respectively. Even a silent owner has to yield. Bit positions and word numbers are zero-based.

| Word | During 32766 and 32767 | From 32768 | Contents |
|---|---|---|---|
| 0 | A | A | 0x67, session byte, 16-bit frame number |
| 1, 3, 5, 7 | released | released | Includes wrap guard |
| 2 | A | B | R37 1 + 10, then 2 + 10 |
| 4 | B | A | R37 8 + 2, then 8 + 1 |
| 6 | C | C | R37 3 + 9, then 3 + 13 |

Both halves always belong to one board. This preserves the bit-133 test pattern, so the dry sample moves from the low half of word 4 to the high half of word 2. A normal MCU mapping would keep PCM16 high and a message word low. The test markers and MIDI words must stay out of any audio sink.

One number costs 12.5% and four whole guards cost 50%, leaving 96 payload bits, **4.608 Mbit/s** or three PCM16 plus three auxiliary words per frame at 48 kHz. A true fourth-frame number averages 3.125% in sync bits, but this test left its intervening positions empty. Repeating the same number saves no bandwidth. Both failed. The dedicated control carries the complete R37 fixture. The projected payload does not claim simultaneous transport of all sixteen original positions.

For a first instrument, use exclusive writers on MCU_D0…D3. Carry the Base number once on a known, dedicated Base lane, then use it to qualify preassigned MCU traffic. Keep control and positive votes in owned message positions with enough lead. The in-band cost of carrying votes on a shared wire remains open. Four full MCU receive lanes alone move 6.144 MB/s. Replicating this guarded layout independently four times would allow twelve PCM and twelve auxiliary words per frame. That projection still needs a four-lane test. CODEC_RX and CODEC_TX retain their own directions, ADC DOUT enable, DSP framing and offset. Share clock timing only. Never put this comparator or an MCU marker into a codec slot.

The same C++ and PIO source builds one SRAM image per chip family, selected by role straps plus the SWD-verified UID on the YDs. At 120 MHz the RP2040 Cortex-M0+ link uses 33,876 bytes text, 128 data and 140,144 BSS, including a 115,200-byte sampler. The Cortex-M33 Thumb softfp link uses 30,552, 92 and 139,680 bytes respectively. Only the RP2040 image ran. The RP2350 link retains the harness pin and identity assumptions and the 120 MHz experiment setting. It makes no claim at 150 MHz. No external RAM, flash writes, SD or isolated target access. Keep imminent queues internal on either chip. The planned 8 MiB PSRAM could retain longer records after contention measurements.

A single shared [permit implementation](permit.hpp) generates the finite data and enable pairs. Queue storage for 12 frames is 768 bytes on A and 720 on each follower, independent of the much larger test recorder. The instrument should keep the lease and exact-frame gate beside the physical serializer. The patchbay consumes aligned dry and return tracks and can mute a missing word. No change to ring access, musical scheduling or effect state is needed. This recorder occupies all four PIO0 state machines, three or four PIO1 state machines and nine claimed DMA channels. Removing the recorder and the mirrors is necessary before budgeting the combined instrument.

## Reproduce offline

Run from `labs/audio-buffers` in the lab checkout. The first command uses only committed captures and Python 3. The second also needs Git objects for the two upstream commits and a C++20 compiler. The third uses the Pico SDK and Arm toolchain.

```sh
python3 -B r67/analyze.py
bash r67/check.sh
bash r67/build.sh
```

[Upstream replay](upstream.sh) extracts R38 `3a5842d90eb6` and R37 `827357d5287d` into the ignored build directory. It verifies all 22,500 R37 records, 24 full witness blocks, 33,792 data/enable pairs and 203 R38 boundary templates. R38’s unguarded late refill produced 2,435 multiple and 2,819 wrong positions. Its normal minimum of 20.345 ns was smaller than its 36.621 ns bin sensitivity. The R67 native test checks the actual pair packing, 189,440 ownership cases across the eight maps and 24 mutations of participant, session/frame, epoch, mask or check fields. No hardware is opened.

The [first build](results/first/README.md) lost seven mirrored clock edges and had four C-to-A bit errors in the legacy negative control. The [second build](results/second/README.md) separated the B/C pulse DMA requests from RX boundaries. One C-to-A bit still failed. The final image delayed only A’s pulsed GP6 sample by one 120 MHz tick. The offline checks retain the failures, reject damaged traces and require complete measurements from all three final passes. The final RP2040 SRAM image SHA-256 is `3ea103ee3b9b4504b5eeb3f451835c9ff0a48cc09047d39937105ac98813f5b4`.

Each archived run contains these files by trial.

- `A`, `B`, `C` hold raw direction samples. The pad trial holds grouped GPIO status samples instead.
- `.rx` records three 352-word arrays, in GP4/5/6 order, little-endian uint32 serialized MSB first. Only the reported word counts are live. `.ack` holds seven received 8-word packets per board, the two alignment witnesses, votes from A/B/C, the delayed-vote window and the final.
- `proof.json` and `stats.json` contain the board reports. [summary.json](results/summary.json) adds decoded counts. The minimum tuple gives estimated ns, bin sensitivity in ns, difference in ns, previous and next burst bit indexes and board pair. `audio_gaps` lists B and C missing sample counts in order. `at133` gives the local OE bins and the levels read at A, B and C. Interpret levels only on an enabled net. Wrong-writer counts for the dedicated control are a hypothetical overlay.
- [run.sh](run.sh) records the trial order. The hardware runner checks the primary live claim, exact image, target identities and exclusive probe. This round is closed. The image is for SRAM launches on the three probed YDs only. It retains a 2.5 s watchdog, 3.5 s arm timeout and 240 s maximum lifetime. Unprobed boards and their serial BOOTSEL paths stayed untouched.

**Handback at 17:47:44 UTC.** All three original `01604f693d9d` flash spans matched 49,152 bytes each. A/B/C heartbeats advanced. GP18–20 and PIO were idle. C reported all six mounts. SWD was deselected, bridges off at epoch 3811. Probe overflow counters remained 1/0/0. Cumulative UART errors rose from 2/10/10 to 2/19/16 across the lab sessions. Their cause was not isolated. Every final control packet, expected UART reply and decoded TDM trial passed its checks.

The normal workbench build embeds the [replay](view.js) and digital downloads. With the existing build in place, run `python3 -B host/site.py`, then `/opt/browser-venv/bin/python -Bu r67/browser.py` against the port 8104 service. The browser test is silent and also checks the offline bundle.
