# R115 · Night Keys

[Try the studio](https://ai.dweomyr.it/minimidi/mmedia/#r115) · [Download the public studio ZIP](https://ai.dweomyr.it/minimidi/mmedia/R115.zip) · [File manifest](results/PACK.JSON) · [SHA-256 list](results/SHA256.TXT) · [Digital measurements](results/checks.json)

Unzip, open **miniMIDI / R115-01 / START.HTM**, enable sound and play the chord. Raise Attack and shorten Release. Try **Alpha simulation** with the same two settings. Switch back to Browser and save the patch. The exported JSON contains only the version and those two settings.

All four pages run directly from files with the network disabled. Each embeds its own engine, scripts, styles and required assets. The miniMIDI mark returns to the card menu. The release tag **N8-C5 · 115.01** appears on the card pages. The hosted studio offers the local comparison without a USB output selector. No account, plugin, remote script or folder scan is needed to play.

| File | Try this | Bytes | Cold open |
|---|---|---:|---:|
| START.HTM | Play D4–F4–A4 together, then A4, F4 and C5. Switch between the R98 sample and the R101 hybrid. | 310,454 | 45 ms |
| MMEDIA.HTM | Open Reed editor, step Drive from 91 to 92, then play. Try Concert bank and Compare SoundFonts. Includes all three illustration sheets. | 14,239,712 | 364 ms |
| APC.HTM | Open Play or use the kit link from Start. Hit the first red block from bottom left to top right. This is the full APC Live web simulator with its own sound and song. | 266,565 | 41 ms |
| ALPHA.HTM | Choose Rehearse. Watch the held chord in bar two, the break and return. Compare Flash + synth with Synth only. This is APC Emulator’s separate R101 digital rehearsal. | 263,713 | 43 ms |

Timings are single fresh-context observations to usable controls on local files in muted Chromium 141.0.7390.37. The first browser chord took 13 ms from click to buffer scheduling. The OS file cache was uncontrolled. Real SD reads, MSC traffic, USB clocks, physical controller, permission prompts on the target computer and speaker output remain unmeasured.

## R121 handoff to Object Store

R114 `507a3d9baecc` keeps MMLAUNCH on LUN 0. Open the **other** volume and find `miniMIDI/R115-01/START.HTM`. No drive letter or card label is assumed. The LUN 1 choice makes all sectors visible to the trusted computer. Keep card data, device identifiers, filenames and screenshots of personal directories private.

1. The ten-file demo folder is 15,194,857 bytes before filesystem rounding. Its ZIP is 10,484,615 bytes with SHA-256 `eef46569aba3d2fb7eaefeca8a9380409195fb5623ba1ac6a9ff1f2e40f2baac`. Two independent builds produced exactly those bytes. The local delivery directory is named in R115 history. The [license](../LICENSE) covers miniMIDI and its original demo sounds. CREDITS.TXT includes dependency notices.
2. Stage only the ten files from that directory in a fresh destination under the R121 procedure, with MSC detached. Preserve the existing R103 path and all other files. Keep the four HTM files beside one another. The extra BANK.BIN is the licensed R98 SD image for the editor’s file check. Its whole CRC32 is `bf5ab681`. The audition embeds the same bytes. Successful browser playback alone cannot establish that firmware preloaded the bank.
3. Publish PACK.JSON last, after syncing and checking the new files. On the trusted computer, verify SHA256.TXT locally against the supplied list, then run `sha256sum --check SHA256.TXT` inside the demo directory. Confirm a fresh LUN 1 read, the marker, the D minor phrase, a real envelope edit and the APC pads. Keep the license and manifest with copies. A labelled synthetic disk needs enough space for the actual files. R114's 832-sector SIMCARD is too small.
4. For an authorized connected check, start on a stopped factory Reed route with one controller. **Alpha USB** uses the explicitly selected native PC Keys output, cable 2 counted from zero. Do not select Panel. Play sends CC73 and CC72 followed by the six note pairs. Each note has a scheduled release after 64 ms. This route produces no browser audio or device acknowledgement. Confirm actual output at Alpha separately. Local Stop retires this page's held notes. Shift + Stop on the instrument is global Panic. The two CC values can change live sound, with no automatic save.
5. If the browser denies file permissions, follow [LOCAL.TXT](LOCAL.txt) using only a checked copy on loopback. Import the small patch, then select the output again. This works without an HTTP device proxy. No physical service was accessed during R115.

## Digital comparison

The two-second take uses 96,000 frames per channel at 48 kHz. Browser interpolates the original mono Reed. Alpha simulation uses the real R101 PC input queue, 48-frame player, flash attack, synth and mixer. The same controls therefore have different musical responses. The table gives PCM16LE CRC32 values before browser monitor gain.

| Attack / Release | Browser | Alpha model left / right |
|---|---|---|
| 5 / 38 | df012e12 | 8626e3cc / 58859586 |
| 127 / 0 | 4202e0c8 | 797cefe1 / 707ad319 |

The browser-routed R101 simulation matched the sanitized native C++ build sample for sample in both takes. The instrumented MIDI output captured the same 14 messages after moving the patch to loopback. Replaying the captured bytes at the score's event frames gave the same edited stereo result. The observed scheduling error was 0.7 ms at most in this run. This measures the test browser's requested times only. The output fixture tested permission refusal, stale grants, interrupted notes and disconnection without opening a device.

The digital output meter saw signal and zero after mute. The real Reed editor changed from `38df0953` to `42465b4e`. Both R98 bank auditions matched. APC pads reported velocities 32, 64, 96 and 127 and produced stereo. The Alpha rehearsal stopped after 109 flash hits. Synth fallback and latched Panic passed. [QA coverage](QA.md) and [browser checks](check.mjs) include relocation, blocked storage and mobile widths.

## Reproduce from labs/mmedia

Use the locked mMedia installation, local Playwright Chromium, Git with APC commit `3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433`, Node 22.24, Emscripten 3.1.64 in /opt/emsdk, GCC 12, make and Python 3. The script extracts the pinned producer into temporary storage. It compiles both web players and [the Keys adapter](alpha.cpp), checks the committed WebAssembly, runs the native reference under ASan and UBSan and exercises the relocated pages in a muted browser. No firmware, hardware or media reader is built or invoked. Set R115_BROWSERS to override the local browser cache.

```sh
out=$(mktemp -d)
bash r115/build.sh "$out/studio"
cmp r115/results/PACK.JSON "$out/studio/miniMIDI/R115-01/PACK.JSON"
cmp r115/results/SHA256.TXT "$out/studio/miniMIDI/R115-01/SHA256.TXT"
```

For the live workbench run the following after building the card. Vite refreshes dist on every build. The separate publish step installs only the exact reviewed public ZIP. The gallery snapshot keeps its regular assets.

```sh
npm run build
npm run snapshot
node r115/publish.mjs "$out/studio"
PLAYWRIGHT_BROWSERS_PATH=0 npm test
```

The existing port 8107 server picks up changes in dist. For a fresh host use `npm run serve`. The larger ZIP and temporary compiler outputs stay outside Git. The app, pinned builder, WASM adapter, snapshot, checksums and test record are committed.
