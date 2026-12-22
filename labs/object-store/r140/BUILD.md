# Reproduce R140

The measured Alpha file and score firmware pin is labs/object-store c591faf598a8. See [link and image fingerprints](results/link.txt). The additional library audition uses the final handoff's library mode. Its private counter reports held keys separately from active voices. All matched scores use the unmodified R139 report fields from the first pin.

## Offline

In this lab checkout, from labs/object-store/r140, use the installed SDK, ARM toolchain, Pico SDK FatFs source and local Probe Hub TinyUSB cache. Set ADA_ARCHIVE if the R112 public tarball cache lives elsewhere. The build verifies its SHA-256. Nothing in these commands opens hardware.

```sh
out=$(mktemp -d)
bash ../r138/native.sh "$out/fixtures"
for mode in audit save files prepare player library
do
  bash build.sh "$out" "$mode"
done
bash rehearse.sh "$out"
for mode in player base prepare
do
  bash build.sh "$out" "$mode" default
  grep -E ' (__flash_binary_(start|end)|__bss_end__)$' "$out/$mode/default.syms"
done
python3 -B report.py
```

Builds default to a no-flash UF2 in OUT/MODE/no_flash/usb140.uf2. The explicitly selected default linker above is for comparing XIP sizes only. Use the first pin to reproduce the five original hashes. The library mode exists in this handoff only. The common API is files::Device in ../r138/storage.hpp. Stick implements sector I/O, session invalidation, poll, protection and time. The foreground owns FatFs. Use one mount and bind a files::Sampler, then pass its io() to R134. During playback only the loader touches the volume. Hold the rolling page private until the mixer accepts it.

## On the assigned panel only

These are records of the authorized operation. No automatic upload, write or claim is part of the build. Follow the current primary BENCH, STOP and release policy. Require the exact target through every ROM transition. Check firmware and power, verify the UID on the running app and in BOOTSEL, then target only that ROM bus and address. The measured images ran from SRAM and the resident player was left in place. All diagnostics have a watchdog and return to it after END. Do not retry a failed write.

1. Recheck the hub and real library using the read-only R103 scanner. The audit, save and files images use UART P2, 115200 baud and LF. Check id for USB140, the full target UID and zero audio and SD enables. Send audit for the fresh-volume check. Only with a new explicit grant, matching initial drive state and unused target may the save image receive save-tide once. It runs batches 6 and 7 with a fresh protected session. The files command is compare. It runs the exact R138 repetitions, unpaced phrase and five paced tests. These pre-conversion commands bind the free-space counts at that step and must refuse today's already staged state.
2. On native Alpha CDC, the Prepare image accepts preview then waits for the exact command `Prepare Tide M142A140` for up to 90 seconds. Preview authenticates the source, media, allocation and fresh path and shows the budget. Any serial byte cancels during conversion. Original writes are spent. For another authorized run choose an unused bank ID, change the matching path and pre/post counts, check free space again and rerun the model. Never delete or overwrite to rerun.
3. Reuse today's completed files with the read-only player. Open CDC, send id and then open. Wait for VERIFIED and READY protected=1. Send `score 5 0 7 64 0` for seven notes on Small. Expect 4000 ms, d5225ac0, peak 7, held 0, active 0. Send finish after the final row. An idle session expires in 30 seconds. The command fields after score are patch, pattern, note count, pages and traffic flag.
4. Patch 0 is Tide, 1 Straight, 2 Octaves, 3 Dense, 4 Loop and 5 Small. Pattern 0 is a chord, 1 staggered, 2 shared and 3 splits. The split pattern takes a placeholder count of 1 and schedules ten notes. For each profile try 1 through 8 until first failure and repeat that count and the last clean count at least three times total. Test 8 and 64 pages for chords and 64 for other patterns. The reference has 25 vectors per patch in pattern order. The private library command uses the separate library build, open then library then score 6 0 1 64 0. No file names or PCM are printed.
5. Set the traffic flag to zero for ordinary playback. With permission to use Bravo, verify R102B and its two cables, then clear it over P1. Use 1 for the last score field on native Alpha CDC. After ARM, send run 8 5 to Bravo, check its acknowledgement and send the single byte G without a newline to Alpha within 1.5 s. Compare the returned HUB and PLAY lines to Bravo stat, then stop and clear Bravo. No other device receives MIDI. No ISO transfers are active.

## Replay the evidence

Run `python3 -B report.py` from r140 in the checkout or extracted evidence. It validates offsets, sizes, parity and paced trials, compares each score to R142, and regenerates results/summary.csv and results/scores.csv. Rows correspond to runs, with grouped maxima and pass counts in scores.csv. For new traces, retain ROW payloads without their prefix in the CSV for the matching batch using the same header. The collector accepts local completed read-only score transcripts with the corresponding Bravo stat lines. It writes allowlisted numeric score fields, excluding service identities, paths and library data.

The USB and SD score tables use the same units. Timing fields are board µs except ms and the one-based millisecond indices firstMiss and firstLate. A zero index indicates no miss. Preload precedes the four-second clock. The reads, bytes and sectors columns count refills, delivered sample bytes and underlying 512-byte sectors after note-on. The columns render, schedule and io are elapsed µs during the mix, refill scheduling and loading. They overlap on different cores. The column max is worst mix duration in µs. The additional USB fields mixed, irq and high give concurrent Bravo activity, cumulative USB host frame µs and longest host frame µs. Count holds and releases with held, active and releases. Some notes finish before key-up. The releases counter records transitions to release, so it need not equal attacks. The score CRC including release and final silence is the musical check.

Rebuild the page from ../web with bash build.sh. Its generated preview uses R139's WASM rendering of the exact R142 score and checks the corresponding CRC before allowing a preview. Physical trials carry no sound. Use the muted browser checks node check.cjs and node check-sound.cjs against the existing local server.
