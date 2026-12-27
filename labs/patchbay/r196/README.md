# R196 · Night Bus

[Play in Patchbay](https://ai.dweomyr.it/minimidi/patchbay/r196/) or open index.html locally. Play loop, toggle a step, select Repeat, then alternate Bypass FX. The kick remains dry. Enable sound is optional. Mute preserves the transport. Stop cancels the loop. The original two bars start clean on each pass.

**Exchange recommendation for R197** · Keep each original session and Grid file byte-exact. Treat mixer fields as audition suggestions. No native writes, no inferred link from a Grid bank to a session. Offer a reviewed miniMIDI mix or explicit render for incompatible destinations. Report unknown send order, pan law, automation timing, sidechain routing, Grid binding, return character and bypass before conversion. Patches, samples and MIDI routes stay with their respective adapters. No engine or firmware changes.

## What the bytes support

All offsets decimal or hexadecimal from zero. evidence.json records archive-relative paths, file sizes, SHA256, field widths and raw observations. The Grid record sample is limited to the first group. Inspect the original for the rest. Ignore AppleDouble metadata for inspection only. Keep the whole tree in storage.

| Interpretation | Observation | Confidence |
|---|---|---|
| Tracks mixer | USER 160780. S1 S2 M1 M2 at 0x2701c+j level and 0x27020+j pan. Drum d starts at 0x26fbc+11d with +1 level and +6 pan. 234/248 pans equal 64 | Unofficial map, plausible |
| Tracks sends | Room 0x26fe8+i, echo 0x26ff8+i in S1 S2 D1–4 M1 M2 order. Drum +8/+9 disagree on 56/124 pairs | Global pair used in preview only. Never mirror |
| Rhythm mixer | RUSE 169092. At 167190+41i, +26/+27 level and pan, +28/+29 A/B. 108/128 pans equal 64. Every candidate strip fits 7 bits | Inferred, physical lane order and A/B roles open. Try reversed sends |
| Global room, delay and bypass | Tracks 0x26ff0 (3), 0x27000 (6), 0x27007 (1). Rhythm 167518, 167526, 167533. Seven of 16 Rhythm sessions exactly match a ten-byte Tracks tuple. Last byte always zero | Bypass polarity untested. No native time, stereo ratio or room model inferred |
| Duck | Tracks 0x27008+5j and Rhythm strip +32. Candidate source, attack, hold, decay, depth. 32/124 and 52/128 nonzero depths. Rhythm source always zero | Envelope shape from Web Tracks. Original demo uses kick and its own envelope settings |
| Tracks automation | First melodic block only. 1676 + 192k for k=8..11 room, echo, level, pan. Five sessions have 222 non-FF positions in total, all in sends | Ride first-block sends uses one position per 1000 frames, holding through FF. Demonstration assumption. No drum boundary extrapolation or Rhythm timing claim |
| Rhythm Grid | One 112-byte NCG fits 16 groups of seven. No signature checked beyond length and extension | Structural probe only. No known reusable native Grid decoder found. Chop and Repeat are explicit original substitutes |

Use Tracks.zip → 00_Circuit Tracks Factory Pack/Sessions/08_SESSION.ncs → Synth 1 → Ride first-block sends for twelve candidate changes. Use pier.ncs → Try reversed sends for level 80, pan 64, room 90 and echo 40. city.ncs, pier.ncs and tiles.ncg are original MIT test probes with deliberately incomplete internals. Never install them.

## Shared code

* fields.js exports inspect(Uint8Array, name) and preview(bytes, name, lane, control, value). Controls 0..3 follow level, pan, first send, second send. Only a detached experimental copy changes. Reject unfamiliar layouts and out-of-range edits. These checks cover mixer access only. R188 and R189 own full session validation. R187 owns whole-tree assembly.
* rack.cpp exports clearRack(), buffer(), process() and bytes(). One instance per rack. Call clearRack before use. Fill 32 consecutive rows of 15 signed 16-bit cells each at 48 kHz. Columns 0..12 are signed PCM, trigger flag, level, pan, echo, room, depth, Grid mode 0/1/2, bypass flag, attack, hold, decay, feedback. Use 0..127 controls and 0/1 flags. Read stereo 13/14. File parsing, preparation and allocation stay outside process().
* Adapted Patchbay studio/mixer.hpp Q12 gain and pan plus usb-descriptors/src/studio.hpp delay, comb and diffuser code at miniMIDI 2f2e0cbc. Unity 100, center 64, full cuts 0/127. Grid chops 1500 of 3000 frames or recirculates the preceding 3000 mono frames once primed. Level and kick-triggered duck precede centered sends. Duck ramps from unity on each trigger. Echo uses 12000 frames and feedback /128. Each return contributes half. Bypass suppresses Grid, duck and wet input/output while delay and room state advance. Mute gates only the monitor. The browser rebuilds the four-second preview on edits. Continuous transitions are tested in the processor.
* results.txt measures 45248 bytes including I/O, 262144 bytes WASM linear memory and 2372 bytes module. Node host timings cover 21 warm batches of 15000 calls, excluding synthesis and UI. Compare batch mean with 666.7 µs per block. No worst-case deadline, board capacity or listening claim. An impulse of 16000 gives echo 8000/4000/2000 at frames 12000/24000/36000 and first room response 500 at 1301. Bypassing the first echo still leaves 4000 at 24000. Test also checks frames 30–33 across a block boundary, duck ramps, reset, clipping and both Grid sketches.

## Replay and rights

Run here with Node 22, Playwright Chromium and Emscripten (set EMXX if needed). The committed HTML embeds the same module. Use a scratch copy to regenerate evidence. Browser tests force silent output and exercise 390 and 1280 widths, standalone, folder, ZIP, five rides, controls, storage and malformed input. Hosted test uses the container address and intercepts the menu destination. The authenticated edge was outside scope.

```sh
sh build.sh
node test.cjs /tmp/minimidi-circuit
node browser.cjs
# From the lab checkout with the existing dist server on 8109
cp index.html ../dist/r196/
node browser.cjs http://$(hostname -I | cut -d' ' -f1):8109/
```

For R199 copy index.html as r196/index.html. Hosted menu is /minimidi. Adjust only that anchor for a gallery-relative root. No MIDI permissions or external requests required. ZIP supports stored and raw deflate through DecompressionStream with size and CRC checks. One ZIP up to 64 MiB, 8192 entries, 512 candidates, maximum 169092 bytes each. Only .ncs and .ncg are inspected.

Obtain [Tracks.zip](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) and [Rhythm.zip](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986) directly from Novation. test.cjs pins both hashes. No redistribution rights assumed. Firmware provenance unknown. No vendor audio or Pack included. See LICENSE and TOOLS-LICENSE. Namir Sayed-Ahmad Baraza’s MIT [unofficial NCS notes](https://github.com/namirsab/circuit-tracks-tools/blob/f064cee7fd9ba755ed768b152a7734ef7e9b114a/docs/ncs-format.md) inform Tracks offsets and [Web Tracks](https://github.com/namirsab/circuit-tracks-tools/blob/f064cee7fd9ba755ed768b152a7734ef7e9b114a/webapp/js/audio/engine.js) supplies the envelope equations.

**Next controlled comparison** · Record exact firmware and Components version, repeat an untouched export, then vary one drum send, one Rhythm send, one automation point, bypass during a tail and one Grid slot in separate copies. Compare full NCS and NCG diffs against drift, reopen and measure digital impulses before promoting any hypothesis. Shared checks 4 and 6 across all nine targets still require rendering and cross-platform transfer. This software study establishes byte preservation and preview behaviour only.
