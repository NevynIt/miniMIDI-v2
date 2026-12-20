# R66 · Name a set on the APC Key 25 mk2

[Open Files & naming](https://ai.dweomyr.it/minimidi/apc-emulator/surfaces.html#files) on Labs or run `make surfaces` from `labs/apc-emulator` and open `build/APC-Files.html`. The single HTML file includes the editor, simulated OLED, R31 music engine and [downloadable R61 replay](../web/surfaces/r66.json). The workbench starts silent. Reload for a fresh virtual card.

## Play it

1. The direct link opens Save As from Patterns. **Show JAZZ 90** plays the editing taps only. To enter from any music page, hold **Shift** and tap the eighth track button under the pads. Release either first. Pick **Save As** at the top left. The **Files** tab also opens and closes this directory.
2. Keep **U** held on the computer keyboard with the APC focused. This plays B4, MIDI note 71. Type on the pads while the key sounds. K8 controls Main, sustain still works and Shift + Stop is Panic. For sound, explicitly enable browser audio.
3. Enter **J A Z Z Space 9 1**, press **DEL**, then **0**. K1 moves the insertion point. DEL removes the previous character. The OLED should show **JAZZ 90**.
4. **OK** previews the destination. Release it, then press and release **Track 1** to save. Repeat the name. The OLED warns and lights **Track 2** for replacement. **ESC** takes you back to your draft. Another ESC discards the draft, and ESC in the directory closes Files.
5. Turn K1 or choose a numbered pad to browse. **Use at boot** opens a separate preview for **Track 3**. Saving a new name leaves the existing boot choice alone.
6. Try removing the simulated card during preview, or select **Fail next write**. The name stays editable after failure. The write needs a fresh preview and confirmation.

Approved B6 layout facing the player. The first number in each row is its leftmost panel note.

| Note | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| 32 | A | B | C | D | E | 1 | 2 | 3 |
| 24 | F | G | H | I | J | 4 | 5 | 6 |
| 16 | K | L | M | N | O | 7 | 8 | 9 |
| 8 | P | Q | R | S | T | ESC | 0 | DEL |
| 0 | U | V | W | X | Y | Z | Space | OK |

**Decisions for this rehearsal.** The keypad follows Jill’s Q28 in the primary checkout’s `labs/orchestration/rounds/R32-B6.md`. Shift + Track 8 remains provisional. The three dedicated confirmation buttons and committing on a fresh release are R66 choices. A pre-held button, a repeated down, an overlap with OK, leaving the page or losing the controller cannot confirm. The editor never executes a name as Lua.

We used R65’s 12-slot limit and 1–24 uppercase ASCII letters, digits or spaces. Outer spaces and reserved device names are rejected. The demo retains `B-SIDE` and `Echo 5` to exercise older names. Typing `ECHO 5` previews the actual spelling `Echo 5`. The OLED font covers the pad alphabet and these fixtures. Arbitrary library glyphs still need a display policy.

## Replay for R61

Run these commands from `labs/apc-emulator`. The checkout needs the R31 sibling sources, Emscripten, a native C++ compiler, Node and Playwright Chromium. The target check also uses GNU Arm Embedded. `make serve` starts the existing lab on port 8103 when it is down.

```sh
make check-files files-arm
node r66/replay.cjs web/surfaces/r66.json
git show 45009875cc35:labs/object-store/r65/replay.jsonl | node r66/compare.cjs
make check-all RIG_WEB=/workspace/labs/virtual-rig/labs/virtual-rig/web
APC_LIVE_URL="http://$(hostname -I | awk '{print $1}'):8103/" node r66/browser.cjs
```

[The fixture](../web/surfaces/r66.json) contains synthetic input only. Start each case with a fresh R31 session and the three demo rows, with NIGHT 8 marked for boot. `atMs` is relative to that case. Apply the three decimal MIDI bytes at the stated port, advance 30 blocks of 64 stereo frames at 48 kHz, then compare checkpoints whose `after` equals the count of packets consumed. The fixed interval is 40 ms. It is a replay cadence, with no measured hardware latency. `feedback` is the last message per pad and track lamp, on output 1. `keybedActions` lists the port and three bytes for each forwarded event.

- Port 0 carries the piano. Hold `[144,71,100]` and sustain `[176,64,127]`. Port 1 carries panel Shift 98 and Track 8 **also 71**. The [dispatcher](../web/surfaces/controller.js) consumes the chord before Patterns can launch scene 8. Track 8 by itself still launches the scene outside Files.
- Panel note 32 enters Save As. The nine taps are `28 32 5 5 6 23 37 15 14`. K1 uses relative CC 48 and K8 CC 55. Value 1 increments and 127 decrements. Note 7 previews. Notes 64, 65 and 66 confirm new, replace and boot respectively. Pad 13 cancels. Clear with palette value zero as in [R20](../hardware/README.md).
- The first case plays through two saves of JAZZ 90 and a distinct boot selection. It expects two revisions, one boot change, one B4 on/off pair plus both sustain edges, zero scene launches and zero drops. There are 12 page/order cases, one full pad sweep and one cancellation case. [The runner](runner.cjs) renders to memory only. [The tests](test.cjs) also check the saved fixture byte for byte. Regenerate deliberately with `node r66/test.cjs --write` after reviewing a change, then rebuild the packed files.

## Evidence and limits

- All 15 cases passed, with 563 MIDI packets, 56 checkpoints and zero unintended scene launches. The R31 host at `aca92995c903` supplies Patchbay, Steps, Lanes, Patterns, Mixer and Sends. R20 at `8195e92` supplies the controller observations. The physical checks belong to R61.
- [Native ASan and UBSan](native.cpp) and WASM produced identical values for all 13 fields and all 1,024 display bytes after 791 commands. Two isolated WASM sessions kept their own directories. Chromium passed four simultaneous touches, keyboard and knob entry, focus loss including Tab during Enter, cancelled touches, simulated port loss, card removal, failed write and retry. The hosted page and packed download delivered identical replay bytes.
- The [C++17 editor](files.hpp) produces a typed save, replace or boot request with a directory generation. The [RAM adapter](sim.cpp) stores a name, revision, BPM and Main. It starts with a simulated boot marker and changes no real files. Full songs, settings, instruments, effects and relative sample references belong to the storage owner. R46 `a26b3941703a` supplied the NIGHT 8 example. The [R65 comparison](compare.cjs) checks six common logical states against `45009875cc35`. It compares names, revisions and the boot marker. Sector writes and failure recovery on media are separate.
- Keep the same editor in the shared firmware. Supply a directory snapshot, preserve ownership of note releases and replace the RAM adapter with Object Store preview, cancel, confirm and boot operations. Validate the generation again at commit. Treat mixed-case legacy destinations separately from new input. The [128 × 64 framebuffer](oled.hpp) reuses [Probe Hub glyphs](../../probe-hub/src/panel.hpp) and has no bus driver. Schedule incremental OLED transfers outside the audio path. The earlier 107.2 ms blocking update makes service gaps a priority to measure with real pads and OLED.
- GNU Arm 12.2.1 `-Os -mthumb` compiled the same adapter for Cortex-M33 (RP2350) and Cortex-M0+ (RP2040). Object text including constants measured 3,514 and 3,674 bytes respectively, with 1,688 bytes initialized data and zero BSS on each. This includes the framebuffer and catalog, excludes stack, linked libraries, music engine and I/O, and needs no PSRAM or SD. The numbers are object sizes. No UF2, board timing, physical sound, camera, media or hardware test was part of R66.
