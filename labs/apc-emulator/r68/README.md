# R68 · Put the printed controls back to work

[Play the A/B comparison](https://ai.dweomyr.it/minimidi/apc-emulator/map.html?build=r68-2) · [Synthetic R61 replay](../web/map/replay.json) · [Printed legends and MIDI protocol](../PROTOCOL.md)

**Recommend B, Shift + Select, for R61.** Hold Shift, tap Select immediately above Stop, release the buttons and choose a lit pad. The picker latches, so the player never needs a third finger. Shift + ◀ returns to the previous page. The default opens on Drums. **Control map → Print map** gives a one-page reference.

## Compare it by playing

1. Enable browser sound if wanted. Hold **U** on the focused APC for B4. Hold the computer Shift key and click **Select**. Hold a blue pad to preview it, then release to switch. B4 should continue until U comes up. Try this again under **A** using Sustain. The **Open chooser** button also sends the selected chord.
2. Select A. Click **Hold Sustain**, wait, play and release U, then try the shortcut. B4 stays sustained. Choose B and open the chooser without lifting the pedal. Switch pages, then lift Sustain. The note should end. Try **Reverse · 20 ms** for the opposite press order. Browser scheduling can vary. Expand the MIDI inspector to see arrival times, input IDs and musical messages.
3. Hold **Other B4 + pedal** and play the same pitch on the APC. Disconnect either APC cable during selection. Its lights return to the previous page, its gestures are cancelled and its notes and pedal are released. The second keyboard keeps its sound. Reconnect and use a fresh press.
4. Turn off **Pad labels** and **OLED**. The first eight pages occupy the top row. Blue means available, green means current and white means under the finger. Release chooses. Tap green or repeat the chord to cancel. A dark pad cannot change the page. Enable **Test all 40** to give the other 30 cells numbered test destinations in violet. Their only action is to echo the chosen position.
5. The OLED adds page names, held-pad preview, knob bank, track mode, Main, transport and recording status. In Files it shows the exact draft, cursor, collision and destination. Navigation works by lights. Use the display to check spelling before confirming a save.

## Why these two

| Gesture | Benefit | Cost |
|---|---|---|
| A · Shift + Sustain | Adjacent to the playing area and leaves Select alone | Needs the same controller on two cables. A player already holding sustain must lift it. A fast pedal followed by Shift could mean either sustain or navigation. |
| B · Shift + Select | One panel cable, Select suggests choosing, and sustain always passes immediately | Select alone also chooses track mode. A quick Select then Shift can open the picker. Verify the reach beside Stop with Jill. |

Both accept Shift first for as long as it stays down. For reversed arrival the [C++ picker](picker.hpp) accepts the second edge strictly before 40 ms. At 40 ms it resolves the first press as ordinary Sustain or Select. In A, a piano edge or early pedal release flushes pending Sustain first. In B, Select resolves on release, timeout or the next normal control. The threshold is a trial value. A short intentional pedal followed by Shift inside that window is genuinely ambiguous. B removes that ambiguity from the musical cable. **Shift + Device** would take the printed encoder assignment and the R66 Files shortcut. A long Shift alone would make ordinary shifted edits time-dependent.

The [host](../web/map/desk.js) binds exact keybed, panel and return IDs to one APC. A guest input has its own pitch and pedal owners. Unknown IDs are ignored. Press ownership survives page changes, including Steps taking both edges of an edited note. Only the matching release can select a destination. Other touches, repeats, cancelled pointers and interrupted confirmations cannot leak into the destination. Losing either port disarms the pair until both inputs are present. This rule protects a half-received gesture even in B.

## Proposed map for R61

| Placement | Action |
|---|---|
| Top row, panel notes 32–39 | Patchbay, Steps, Lanes, Patterns, Mixer, Sends, Drums, Files |
| Next row, notes 24–25 | Voice and Space are working previews of instrument tone and effect returns |
| Right column 82–86 | Clip Stop, Solo, Mute, Rec Arm, Select set a persistent track mode. Press Track 1–8 to apply it. Green identifies the mode. Track lamps reflect state. |
| Shift + tracks 1–4 | ▲ and ▼ change input or lane banks, otherwise track focus. ◀ returns to the previous page. ▶ cycles forward. |
| Shift + tracks 5–8 | Volume, Pan, Send, Device assign K1–7. Send steps through off, A, B and both on sources 1–5. Device restores page controls. K8 stays Main. |
| Play / Pause, Stop All Clips | Pause preserves position. Stop rewinds and disarms. Shift + Stop is Panic, including inside the chooser. Shift + Play resumes from Panic. |
| Record | Stopped, arm the selected track. Play starts recording. Shift + Record switches between Play and first routed APC note. While playing Record starts or finishes a take. Guest notes only monitor. |
| Patterns | Four pad rows launch clips, Shift reaches slots 5–8. Bottom pads launch whole scenes. Use the printed Mute mode for mutes. Track 8 by itself never launches a scene. |
| Files | Use the top-right chooser cell, freeing Shift + Device. K1 navigates or moves the cursor. OK previews. Fresh track releases confirm 1 new, 2 replace, 3 boot. ESC exits. Cancelling the chooser retains the draft. Changing pages cannot save. |
| Drums | Eight kit selectors on top. Eight colored 2×2 blocks beneath, four across by two down. Each block gives 96 and 127 above 32 and 64. One-shots retain tuning and decay across a kit change. |

The [views](../web/map/views.js) reuse all six [R31 factories](../web/surfaces/pages.js) from `aca92995c903`. The [R66 editor](../r66/README.md) at `abdf37596095` keeps its approved 40 characters and controls. The original workbenches retain their own shortcuts. [R20](../hardware/README.md) at `8195e92` established the two cables and clearing with palette zero. Use the mk2 legends and the manuals linked in [PROTOCOL.md](../PROTOCOL.md). The printed roles here are proposed miniMIDI assignments. R47 `3027d79abf03` informed arming on Play or first note. This R31 demonstration uses its own stock sequencer, with no external clock, serial Lua or Studio integration.

The [session adapter](../surfaces/session.cpp) uses the stock patch and mixer. It reserves preview channels 15 and 16 for the two keyboards and preserves the original port IDs at the surface boundary. Cutting the direct Keys path releases just that preview source at the cut destination. Panic quiets all local voices directly and unhooks the local sequencer sink while draining its tails. Ten quick play/pause cycles previously filled one 32-event block with emergency releases. The regression checks silence and zero drops. The [drum preview](drums.hpp) adapts triangle and noise voices from the MIT [Sequencer kit](../../sequencer/pico/kit.hpp). These eight tunings feed the Kit strip. They audition hits locally, without writing drum events to a take or loading sample banks. Files still stores an in-memory summary.

## Reproduce and replay

**Hosted upgrade.** The earlier Files build could leave a cached copy of `surfaces/stock.js` without `_mapHit`. The chooser now ships its engine and callers together at `map/chooser-r68.js`. Run `make surfaces` after source edits to rebuild that generated asset and the standalone page. The prefix test keeps the older engine URL incompatible to catch accidental reuse.

From `labs/apc-emulator` in this branch, with Emscripten, Node, Chromium Playwright, native C++ and GNU Arm Embedded available, run

```sh
make check-map map-arm
node r68/replay.cjs web/map/replay.json
APC_LIVE_URL="http://$(hostname -I | awk '{print $1}'):8103/" make check-all files-arm map-arm RIG_WEB=/workspace/labs/virtual-rig/labs/virtual-rig/web
```

`make surfaces` produces `build/APC-Chooser.html` with the WASM engine and replay embedded. `make serve` starts the shared workbench on port 8103 when down. The [browser checks](browser.cjs) also produce `build/r68/APC-control-map.pdf`. The [tests](test.cjs) compare the synthetic fixture exactly. Use `node r68/test.cjs --write` only to regenerate a reviewed change.

Start each [replay](../web/map/replay.json) case from a fresh instance. Input times are absolute milliseconds within each case. The [runner](runner.cjs) polls every millisecond and renders whole 64-frame blocks due at 48 kHz. Process simultaneous messages in array order. Port 0 is APC keys, 1 is its panel and LED return, 2 is a separate keyboard. A checkpoint gives the event count, time, page, musical and gesture state. The expected MIDI rows include time and port. The LED checks compare current green, available blue, white preview and zero for free cells.

For example, hold B4 on port 0 with `[144,71,95]`. Send `[144,98,127]` then `[144,86,127]` on port 1 for B. For A replace the second event with `[176,64,127]` on port 0. Release the chord either way, tap panel note 35 for Patterns and release B4. Expect one B4 pair, no CC64 on the musical path, and no scene launch. For the reversed A test compare Shift arriving at 39 and 40 ms. Check the actual cable skew, finger reach, LEDs and incremental OLED service on the assigned bench before fixing a threshold.

**Offline results.** 65 cases, 1,741 MIDI packets, 84 host events and 137 checkpoints. Both press and release orders passed at gaps of 0, 20, 39, 40, 41 and 160 ms. Both strategies accessed all 40 cells. No unintended launches, event drops, held notes or pedals remained. A positive control launched a scene deliberately. Native ASan/UBSan and WASM agreed on all flags and ten fields over 1,550 transitions. Chromium passed three simultaneous touches, held B4, disconnects, cancel, both entry points, mobile widths, return navigation and the replay download. Audio was checked in muted buffers only.

**One firmware path.** `make map-arm` compiles the same stock session, picker, Files and engine sources and produces a relocatable link and map per target. GNU Arm 12.2.1 with `-Os -mthumb` measured 46,472 text bytes for M33 and 48,482 for M0+. Each linked object uses 3,812 initialized bytes and 161,600 BSS bytes. The picker bridge alone uses 28 initialized bytes. No PSRAM or SD is required here. These are internal-memory estimates before startup, stacks, libraries, USB and display drivers. The browser still owns the page bindings. No deployable firmware, physical audio, APC, camera or board timing was tested in this offline round.
