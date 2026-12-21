# R39 · Three YDs take turns on GP4

[Live replay](https://ai.dweomyr.it/minimidi/audio-buffers/?v=R39#r39) · [Direction review](REVIEW.md) · [Final log and handback](results/bench.txt) · [Raw captures](results/samples.tar.xz) · [Decoded cases](results/replay.json)

**All six bounded D0 trials passed on 20 December 2026.** A supplied both clocks and also sent data. A, B and C each received the other two patterns on the existing GP4 wire. Across 93 frames we found **zero bit positions with two sampled output enables** and **zero wrong driven words in 768 receiver checks**. GP5 and GP6 stayed separate. No wiring changed. The speakers and microphones stayed off.

For R32, keep dedicated lanes as the default. The shared option cost half a frame in guards alone. These short digital bursts show that this harness can exchange data with that spacing. They leave the electrical switching margin, behaviour under continuous load and fault containment on a future stack open.

## What established release before the first shared turn

1. **Direction logic.** [R67](../r67/README.md) reproduced 304 co-enabled positions with a missed frame and 32 with every fourth frame numbered. [R72](../r72/README.md) found ambiguous crossings at eight blank bits. Its smallest observed level gap with 32 blank bits was 1.917 µs. We checked the [actual PIO paths, waits and exits](REVIEW.md) against the RP2040 manual, kept every frame numbered and reserved 32 blank bits across every boundary, including wrap.
2. **Isolated enables.** Each writer alone sent a word at bit 64 of frame 0, 128 of frame 1 and 192 of frame 2. The last word was all low or all high. For each ending we repeated the burst to sample GPIO status independently of PIO direction. Both peers stayed released. CTRL was 7 with normal overrides and the pad read 0x42. The parked state was checked before changing the mux.
3. **Static pulls.** After each burst the next board in A → B → C → A applied a weak pull against the final bit and then with it, clearing the pull and checking all pads after each polarity. After 5 ms, each YD checked the pad input and 65 local reads. All three read 000 together for down and 111 for up across all 24 applications per pass. The [first pass](results/isolation.tar.xz) and [log](results/isolation.txt) preceded the second complete pass in the final session. All 48 applications passed.

| Isolated writer | PIO direction pulses, low / high ending | GPIO OETOPAD rises, low / high ending | Pull provider |
|---|---:|---:|---|
| A | 96 / 96 | 80 / 81 | B |
| B | 96 / 96 | 80 / 79 | C |
| C | 96 / 96 | 77 / 79 | A |

These are the final pass counts. PIO direction records include local clock mirrors and resolve every expected bit. GPIO status is a separate, slower capture at about 2.67 reads per bit. It can miss a pulse or the gap between pulses. We checked all three windows, the last driven level, and agreement before and after the output override. The GPIO window fit uses the 640-bit distance between the first and last centres, with less than five bits of start error and four bits of width error. Static pulls and digital samples cannot establish leakage, instantaneous current or a sub-sample overlap.

## How one wire carried the grant and the payload

The [same SRAM image](bench.cpp) ran on all three YDs. A launcher identity and two matching strap reads selected the role. The host started each finite phase over the probe UART and selected test faults. GP4 carried the proposed map, the votes, the commit and the data. There was no second grant wire. Each phase started with eight unframed clock cycles, with host pauses between phases.

* A sent `0xd3000000 | (session << 8) | frame` at bit 0. B and C compared all 32 bits against the next expected number before enabling a turn. In the isolated fixture only, followers instead checked the FS pulse so the writer could drive GP4 alone.
* A proposed the map at bit 128 of frame 0. A, B and C each voted in that word of frames 1–3 respectively. Frame 4 carried A’s commit only with all three votes. Each participant checked the map, vote mask and commit locally. A spent grant and a repeated session were rejected after each group case.
* The first trial gave one writer the middle word per frame. The rotation used bits 64, 128 and 192 in the orders ABC, BAC, CAB, CBA, BCA, ACB, twice. For example, in session 102 frame 5 all receivers read `d3006605`, then `90788016`, `a0a14e8a` and `b0e259a3` in the active words. The replay can also show the unscored readings in released slots.

| D0 case | Votes seen on each board | Payload words | Observed outcome |
|---|---|---:|---|
| GW0101 | ABC | 3 | Wide turns, one per writer |
| GP0102 | ABC | 36 | All six orders twice |
| GN0103 | AC | 0 | No commit, all 36 payload slots released |
| GV0104 | ABC | 24 | B stopped sending after voting. A and C detected B missing. All 12 B slots stayed free |
| GP0105 | ABC | 36 | B rejoined under a new grant |
| GP0106 | ABC | 36 | New grant and full repeat |

Across **23,808 framed bit positions**, the decoder matched 93 sync words, 28 control words and 135 payload words to the local directions and all three wire captures. The 270 payload comparisons against peers break down as A 86, B 98 and C 86. The 48 deliberately vacant payload slots were checked for release. No other expected turn was missing.

At nominal 12.288 MHz BCLK and 48 kHz, one 256-bit frame lasts 20.833 µs. Each 32-bit gap costs 2.604 µs. Four gaps use 128 bits, the number uses 32 and payload gets **96 bits or six PCM16 samples**. That is 37.5% within a full data frame, or 576,000 bytes/s if sustained. Including setup, a 12-frame rotation carries 1,152 payload bits in 4,352 framed clocks (26.47%), or 4,384 clocks with the four preludes (26.28%). Host pauses further reduce the measured session rate. We did not stream continuous audio.

## What failed on separate lanes

* [Trigger](results/trigger.txt). The initial recorder never returned completed stats. DMA 2 inherited DMA 1’s chain target, rearming the trigger. Starting channel 2 from its own defaults terminates the chain. The recorder also checks completion and the final write address.
* [First bit](results/primer.txt). A’s first direction pulse began with FS at sample 35. The mirrored BCLK fall appeared at 36. The original decoder rejected this as stray output. The [saved pilot](results/primer.tar.xz) now passes only when that pulse spans the fall and begins no earlier than FS. Regression tests also advance the pulse or cut it short and require rejection.
* [Incomplete vote](results/ballot.txt). A and C saw masks of 7. B saw 3 and a different wire checksum. The host halted before commit. The [saved registers](results/ballot.json) lack raw samples for that failure, so an edge sampling error is a hypothesis. We moved B and C’s four-pin receiver one 120 MHz tick later, matching A, and kept the numbered comparator timing unchanged. The runner now retains partial captures on a rejected vote. The mismatch did not recur in two complete separate-lane passes or six shared trials.

The [separate-lane rehearsal](results/rehearsal.tar.xz) and [log](results/split.txt) cover wide turns, rotation, B entering one frame late, a damaged third number, no B vote, B silent, rejoin and a cut clock. We repeated all eight before the final isolation tests. Late B stayed off. On a damaged number both followers parked and the scripted leader suppressed its payload from that frame. In SC0018 the clock stopped after 128 full bits. B had one incomplete pulse at bit 128 and then released, with over 31,000 subsequent direction reads clear. The incomplete word was excluded. Deliberate timing faults stayed on separate lanes.

## Reproduce from the lab directory without hardware

```sh
bash r39/check.sh
python3 -B host/site.py
/opt/browser-venv/bin/python -Bu r39/browser.py
```

The first command needs the Pico SDK, Arm toolchain, CMake, Ninja, native GCC, Python 3 and Node. It builds both profiles, checks 8,404,992 queue positions with sanitizers, replays the archived captures and rejects damaged records. The last two commands refresh the [workbench](../README.md#reproduce-offline) and check it on port 8104 plus the standalone file using Playwright. The page reads saved traces only. A physical rerun requires a new assignment.

The [decoder](judge.py) compares independent expected words, local enables, checksums and wire samples. The final archive contains 7,033,583 uncompressed bytes. Each case has a manifest and files A, B and C. Each phase reserves 32,000 bytes for the enable recorder (use the manifest’s `size`), then 1,536 bytes for GP4–7 snapshots (eight nibbles per little-endian word, earliest in the high nibble). The shared decoder uses GP4 only. SHA-256 of the compressed archive is `3d27f7f6acf2866e20b313aef72e0f2287815c07d531eb3890a6a301ce5cd0ad`.

| Same sources, internal SRAM | Text | Data | BSS | Evidence |
|---|---:|---:|---:|---|
| RP2040 Cortex-M0+, soft-float | 28,772 B | 160 B | 136,052 B | Physical, 120 MHz, image `ac4823dc60b8` |
| RP2350 Cortex-M33, soft-float | 25,728 B | 120 B | 135,588 B | Arm build only, image `4f95c4335629` |

Recording consumes 134,144 bytes of BSS for four phases. The build reserves an 8 KiB guarded stack. No flash writes, PSRAM, SD or codec transfers were needed. Keep the [finite queues and ownership checks](plan.hpp) separate from the bench recorder when integrating them. The 120 MHz PIO timing depends on the system clock. Recheck it and the pad behaviour before using a different target or sharing a codec lane. The fixture trusts the leader and host and lacks independent electrical exclusion of a faulty driver.

## Silent handback

At **21:09:05 UTC** all three YDs were back on the dedicated-lane workbench `01604f693d9d`. All 49,152 flash bytes checked per board matched, heartbeats advanced, GP4–9 enables were clear and GP18–20 and both PIOs were idle. C reported six mounts and A was absent as a PC device. Probe slot 0 had all bridges off at epoch 8105. UART errors rose from 9/50/32 to 9/52/33 during the earlier work, with cause unresolved. They stayed constant throughout the final session. Overflow counters stayed at 13/1/0. The bench was released.
