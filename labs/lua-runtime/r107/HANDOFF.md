# Afterglow · second APC Live set

**For the APC owner** · R107, offline. The original factory song stays on boot. [afterglow.hpp](afterglow.hpp) and [r105.patch](r105.patch) are the entire integration. The patch targets the R105 player at `64061fdd9210dfe88fb06931cbe32bf4b68a3c8a`. Copy the header into `labs/apc-emulator/r101/` and apply the patch with `patch --fuzz=0 -p1` from that lab. No SD, Delta, PSRAM, browser, script VM, control connection or new render clock is required. No image was installed.

- The header contains 141 five-byte hits and an optional selector and SHOW cue function. A caller with a song library can just call `r107::populate(spare)` on a fresh factory **copy**. Keep the existing wiring and voices. Never populate the live song mid-phrase.
- The patch puts one spare Song beside the existing Panel, initialized directly after `p.init()`. No Song-sized stack swap. The owner calls `sets.select(p, r107::Set::Afterglow)` or `sets.select(p, r107::Set::Stock)` only between songs, via two previously unused Home pads. A busy transport, pause, record, arm, queued input, held voice, pedal, Shift or Panic refuses a switch. Both sets keep clip and mixer edits in RAM. The file slots remain shared and untouched. Rebuilding the sequencer when switching clears transport history. Budget this for stopped use only.
- On a branch combining R118, treat a set change as a musical edit for any outstanding draft. Keep the selector inside existing input ownership, epoch and SHOW checks. Preserve the stock SHOW path. Only an accepted Afterglow SHOW resets the clip heads to A and uses the new cues. Normal Play stays live. No new lamp protocol. R105 itself has no physical USB host or lamp driver.

### With the R118 musical console

Apply **R118 first, then R107**. The selector now fits both plain R105 and the M1-patched R105 with matching context. Keep the M1 `++musicalEdits` check before the early return from `sets.pad`. This prevents a ready console phrase for one song from landing in the other. When merging by hand, retain both the existing SHOW revision bump and the Afterglow branch.

`bash r107/link.sh --console` cross-links stock, the second set alone and the second set with M1. It also runs [a native pending-edit check](pending.cpp) against the same combined player. The test queues a Stock phrase from the R118 fixture, presses Home pad two at block 3999 and checks that block 4000 rejects the old revision. [Both Songs remain byte-identical to their pre-edit contents](results/console.txt). This checks the command and render-owner code locally. The control transport stays simulated.

## Play card

1. From stopped with hands and pedal up, tap and release Shift for Home. Tap the **second pad from the left on the bottom row** for Afterglow. The first pad selects Stock. Selection opens Scenes in Clip Stop mode. On the panel cable 1 these are 98 then 1 or 0, with a release after each. R105 native USB receives keys on cable 2. A local mk2 sends keys on cable 0.
2. **One gesture** · Shift + Record or the existing SHOW command plays eight bars at 120 BPM. Stop interrupts. Shift + Stop latches Panic until fresh Play. To play by hand instead, follow the table starting with fresh Afterglow. Use Play for the first run. For repeat hand runs tap A from stopped to start there. The prepared SHOW always starts on A.
3. **Return to Stock** · Stop and release everything. Tap Shift to reach Home, then the first bottom pad. Shift + Record gives the original performance. Nothing saves automatically.

| Bars | Do this while the preceding section is playing | First frame | Musical result |
|---|---|---:|---|
| 1–2 | Play 91, then cue B with side button 83 in bar two on beat three | 0 | D octave, layered kick and hat, rising Reed |
| 3–4 | Hold D4 from 168000. Pedal down 180000, key up 204000, pedal up 228000 | 192000 | C bass and a denser Kit. Blank B Reed keeps A sounding. Live and loop D4 can end independently. |
| 5–6 | In bar four tap C 84 at 312000, then Clip Stop Kit 64 at 336000 and Bass 65 at 342000 | 384000 | B-flat passes to Pad. High Bell answers. Omit both stops to hear B carry through C. |
| 7–8 | Cue D 85 at 528000, bar six beat three | 576000 | Bass and drums return together on A. The last beat leaves space for D. |
| End | Stop 81 | 768000 | Quiet immediately. Shift + Stop clears the owner too. |

From `labs/lua-runtime`, run `bash r107/check.sh` for the native comparison and `bash r107/link.sh` for the offline RP2350 link. [Expected attacks](attacks.csv) use 48 kHz frames, zero-based track, step and Kit layer, source scene A–D or live. At frame 168000 the two Kit hits precede the live D4 in track order. [Results](results/native.txt) show all 151 attacks, 72 melodic releases and 38 additional Kit/Bass attacks without the stops. The hand sequence and SHOW match over every stereo sample. Stock matches the unpatched producer before and after switching. The optional selector occupies 3,676 bytes. [R105 copy-to-RAM link](results/link.txt) moved the flash end by 496 bytes and SRAM end by 4,176 bytes. These include compiler layout effects. No target timing, physical controls or listening test.
