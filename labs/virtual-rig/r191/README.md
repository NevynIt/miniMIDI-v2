# Pattern proof · R191

[Open Virtual Rig → Circuit](https://ai.dweomyr.it/minimidi/virtual-rig/r191/). Play Glass stairs silently or enable sound first. Tap a lit step. Compare the changed opening note. Stop cancels playback and detaches the MIDI input. MIDI is optional, input only, permission by click. This test used a simulated port. No files leave the tab.

## Repeat the comparison

Obtain Novation’s [Tracks.zip](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) and [Rhythm.zip](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986) privately. Keep those names under /tmp/minimidi-circuit. Check inputs.sha256 there. No vendor files, patches or audio included. Open each original ZIP locally. Use the session menu and compare Play original with Play change. Save new Pack ZIP makes a fresh download. Keep it separate. ZIP compression and timestamps can change. The comparison covers paths and decompressed bytes including hidden entries. Folders and standalone sessions support saving a single matching file only. Other layouts have limited read-only previews. Missing samples and patches always use Tines.

Each row starts again from the original. Addresses are zero based. Length is one byte.

| Pack and session | Proposed change | Address | Raw decimal | Events |
|---|---|---:|---|---:|
| Tracks Factory 00_SESSION | Synth 1 step 1 slot 0 pitch |772|55 → 57|6|
| Tracks DLR Bristol | Synth 1 step 0 slot 0 pitch |744|48 → 50|3|
| Tracks Shadow Child 1 | Synth 1 step 0 slot 0 pitch |744|75 → 77|23|
| Rhythm DN 1 | Block 0 step 0 velocity |743|96 → 48|5|
| Tracks Factory bank 00 | Slot 7 cutoff candidate |3648|43 → 42|inspection only|

See proof.json and native.txt for exact paths, sizes and both SHA-256 values. Python used immutable snapshots, R187 assembly, per-file adapters, old-hash guards, approval tokens, exclusive directory creation, reparse and reversal. All five saved trees passed. Chromium independently changed copies and validated every entry after ZIP encoding. Python compared all five downloaded trees against the originals including the other 363 Tracks or 149 Rhythm files. Stale approval, duplicate destination and truncated NCS rejected. An unfamiliar synthetic session played read only.

## Replay offline

Run in /mnt/data/Circuit/R191. The site/ directory is the portable web root. Use localhost or HTTPS for SHA-256 and MIDI. The Labs link targets /minimidi. In a gallery set that link to the gallery root. No backend required. Keep the JS, WASM, JSON and licenses together. The Python verifier needs only Python 3.10+ and the local inputs. The browser test needs Node and Playwright Chromium already installed.

```sh
sha256sum -c dependencies.sha256
python3 -B evidence.py
python3 -m http.server 18191 --bind 127.0.0.1 --directory site
# In another terminal in the same directory
node test.cjs http://127.0.0.1:18191/
```

The test also accepts a Labs prefix. For the live lab run node test.cjs http://127.0.0.1:8106/minimidi/virtual-rig/. From the checkout, sh r191/stage.sh assembles the export from pinned local dependencies. sh r191/mount.sh copies only the allowlisted site into a clone of the existing hosted build at build/hosted-r191 and refreshes the server modules. Launch node build/r11/hosted.mjs inside that clone on an available Labs port.

```sh
python3 -B rig.py fixture my-synthetic
python3 -B rig.py diff my-synthetic/before.ncs my-synthetic/after.ncs
python3 -B rig.py preview /tmp/minimidi-circuit/Tracks.zip 0
# Review the preview before supplying its approval digest
python3 -B rig.py save /tmp/minimidi-circuit/Tracks.zip 0 "$approval" new-tree
python3 -B rig.py diff /tmp/minimidi-circuit/Tracks.zip new-tree
```

Tracks picks 0–3 follow the three Tracks sessions then the bank. Rhythm uses 0. Diff accepts two files or two trees (ZIP or directory) and prints JSON lines with sizes, hashes and hex runs up to 32 bytes. Keep reports private. The original synthetic RUSE-shaped pair is for the comparator only. For a future authorized Components or device comparison record the version, export an unchanged control, then independently perform one table edit on another copy. Diff both against the source and each other. Check the first unexpected offset and any normalization before accepting a write. Never install the synthetic fixture.

## Boundaries and provenance

High confidence in byte preservation on these two inputs. Pitch and velocity are plausible interpretations. The browser uses Synth 1 or Rhythm block 0, forward straight sixteenths, six ticks per step, masks and low gate bits, with notes clipped at pattern end. Rhythm hit order, sample inheritance and filter scaling remain hypotheses. No swing, probability, ties, scenes, FX or automation. Playback compares note structure through the existing R164 Tines sound. No native timbre, firmware version or device acceptance claim.

Four pairs of different nonzero stereo PCM hashes are in browser.txt. The hosted muted run rendered each full pattern in 10–22 ms on this host. R164 WASM uses 2 MiB linear memory plus JS stereo buffers at 192000 bytes/s. Events and buffers are prepared before rendering 1–32 frames per call. Native time and process peak RSS are in native.txt. Whole-tree work stays on desktop. Shared checks 2, 3, 4 and 6 cover playing, positions, rendering and exchange for future consumers across all nine builds. No common runtime changes or firmware builds.

miniMIDI MIT sources R187 7846e4d8, R188 b88efb9d, R189 31d6b49c, R190 d2f425c and R164 1b2d4337. See dependencies.sha256 for exact adapter and engine bytes. R188 and browser layout credit [Namir Sayed-Ahmad Baraza](https://github.com/namirsab/circuit-tracks-tools/tree/f064cee7fd9ba755ed768b152a7734ef7e9b114a), MIT. ZIP support uses [Arjun Barrett’s fflate 0.8.3](https://github.com/101arrowz/fflate), MIT. See notices.txt and fflate.txt. Glass stairs and synthetic fixture are original MIT examples. Novation content rights are separate.
