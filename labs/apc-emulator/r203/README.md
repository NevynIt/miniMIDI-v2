# R203 · Circuit Duet ZIP import

[Play on Labs](https://ai.dweomyr.it/minimidi/apc-emulator/circuit/) or open Circuit.html. The hosted instance was verified through the container network on port 8103. The public route returned the expected sign-in redirect. For Studio, copy **controller.html** next to Studio's index.html. It includes the playlist return link already. Both pages are self-contained. No Studio checkout was modified. The gallery variant expects a root two levels above its folder.

1. Choose **Open a Circuit ZIP, file or Pack folder**. Use **ZIPs** to open the original [Tracks.zip](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) or [Rhythm.zip](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986), or select both in one operation. Each new selection replaces the file list. Processing remains local.
2. Check for 31 Tracks projects across Factory, DLR and Shadow Child (16, 7, 8), or 16 Rhythm projects. Both together give 47. Select a project under its Pack. Try Hello Tracks or DN 1. **Preview selection** loads a stopped phrase. ZIPs default to the first supported block with notes. Uncheck the automatic choice for a specific block.
3. **Go to Play**, enable sound and press Play. Edit pads and try APC K1. Stop releases the sequence. No source files change. As in R195 this plays only the first 16 steps of one block on Reed, one note per step at 120 BPM. No original audio, arrangement, swing, chains, automation or sample flips. Rhythm mapping remains experimental. Existing NCS, folder and patch inspection choices are separate.

## Boundaries

The ZIP reader adapts object-store R197 4f1cd44961e4 (NevynIt MIT). It reads central directory metadata, ignores Mac resource forks and only decompresses NCS members. It checks bounds, names, member size, compression, CRC32 and basic R195 session compatibility. No disk extraction. Up to two ZIPs, 64 MiB combined, 2048 entries per archive, 128 sessions total, 200000 bytes per session compressed and expanded. Stored or raw deflate only. Use a folder if the browser lacks raw deflate. Unfamiliar, damaged or oversized sessions reject the selection and keep the current phrase. Other member contents are not validated. Folder and standalone inputs retain the original 2048-file and 200000-byte selection limits. No ZIP writing, new engine or device protocol. Shared checks 1, 2, 5 and 6 are partial browser tests only. No target releases.

## Reproduce

From labs/apc-emulator/r195 or the staged source/r195 folder with Node 22, Playwright Chromium and Python 3, keep the downloads in /tmp/minimidi-circuit. Verify against inputs.sha256. The static server serves only web. The R195 regression tests additionally reference /mnt/data/Circuit/R187 inventories and R188 and R189 synthetic fixtures.

```sh
python3 make.py > ../web/circuit/index.html
python3 make.py --studio > controller.html
python3 make.py --gallery > gallery.html
node ../r203/check.cjs http://127.0.0.1:8103/circuit/
node ../r203/check.cjs
node browser.cjs controller.html
node hosted.cjs http://127.0.0.1:8103/circuit/
node test.mjs
node sessions.mjs
python3 packs.py
```

With no argument check.cjs opens the staged Studio companion. hosted.txt records all 47 project previews and muted Web Audio peaks from the hosted page plus one independent audition per ZIP. The test checks a live gate, nonzero digital output and zero gates at Stop. Peaks are activity checks, not fidelity comparisons. studio.txt records all previews and representative playback in the portable file. Both check truncation, missing sessions, oversize and CRC errors, unchanged pads after rejection, standalone CPB/SYX inspection and no further network requests. regression.txt covers standalone NCS, folder, sound sync, mock MIDI disconnect, keyboard return, replay and ZIP hashes. No vendor Pack data is bundled.
