# APC Live

[Play in the lab](https://ai.dweomyr.it/minimidi/apc-emulator/live/) · [One HTML file](https://ai.dweomyr.it/minimidi/apc-emulator/live/APC-Live.html) · [WeAct RP2350B](../artifacts/APC-Live-weact_r80.uf2) · [Pico 2](../artifacts/APC-Live-pico2.uf2) · [Pico](../artifacts/APC-Live-pico.uf2)

Jill’s direct interface trial, 21 December 2026. The bench is being rebuilt. The native and browser runs and the UF2 checks are offline. There was no flash, physical port enumeration, webcam or sound test on a board. This work opens no queued round.

## Try it in a minute

1. Enable sound and press Play. The initial MIDI patch connects the keybed to green Reed. In the browser click Enable keyboard, then play Q, E and T. Play as lets you try the Guest and USB inputs with the same virtual keyboard.
2. Open Scenes. Choose a populated slot in the green column, or press a button to the right for the whole row. A blank slot lets the previous part continue. Shift + pad selects without launching. Launching from rest also starts the transport with the other enabled parts.
3. In Clip Stop mode press the button below Reed. While it blinks, a second press cancels. Once dark, the same button restarts Reed from the beginning on the next bar. The other tracks keep playing. The browser labels the next action with ■, ▶ or … and shows an empty track with a dash.
4. Go to Steps. The four rows are one beat divided into sixteenths. The last row chooses among eight beats. Tap a step to toggle it or hold it and strike a key to write pitch and velocity. The lowest right button switches to 32 steps for one track. In this view the first row picks the part. The four remaining rows read left to right. Shift + left or right changes the pattern you are editing. Changes in either view share the same score.
5. Press Shift alone for the chooser. Tap a destination or press Shift alone again to cancel. A shifted panel action uses the printed shortcut and consumes the gesture. Opening a page leaves the musical routes alone.

## Controls

| Gesture | Result |
|---|---|
| Shift + right button | Choose Clip Stop, Solo, Mute, Rec Arm or Select. Release Shift, then press under a track. The choice persists across pages. |
| Shift + bottom 1–4 | Move the focused row or part. In Steps change beat or pattern. |
| Shift + bottom 5–8 | Volume, Pan, Send or Device. Repeat Send for X and Y. K8 stays Main. Hold Shift while turning to adjust by one. Device includes level and pan for the eighth part. |
| Play, Record, Stop | Play pauses or resumes. Record writes to connected armed tracks, automatically arming the selected part if none are armed, or Kit in Play. One hit per sixteenth, quantized. Record again to end. Stop rewinds and ends recording. Shift + Stop silences the engine until Play. |
| MIDI and Audio | Tap to toggle a cable. Shift + pad inspects the route. Columns keep part identity. The Seq row gates each part’s own score. A MIDI rewiring or insert change retires sounding voices to avoid stuck notes. |
| Mixer | Same matrix as Audio. Pads select without changing cables. The first three side buttons monitor Main, Cue or Print. X and Y feed separate short delay returns to Main. |
| FX | Select a part and port. Set one source effect on row 3 and one destination effect on row 4. Dry bypasses the source effect for this cable alone. Counts show the scope of shared edits. |
| Play | Row 1 picks one of eight kits. The top four side buttons choose 8 × 4, 32 × 1, 16 × 4 or 8 × 8. Hold the selected kit to reach the louder layer of the last two layouts. Blocks group sounds, brightness shows strength. |
| Voice | Pick a part then a program. Rows 3–5 control tone, attack and release of the melodic parts. Incoming CC 7, 10, 73, 72, 74, 91 and 93 drive level, pan, attack, release, tone and the two sends. Program Change selects modulo eight. |
| Macros | Row 2 captures a snapshot of strips, patches, FX and kit in RAM. Row 1 recalls. Row 3 selects the program. Tempo uses a row of white pads, with the current preset bright. These snapshots are session-only. |
| Edit | Open from Steps or Scenes. Copy, then tap a source. Reopen Edit and pick Paste, then tap the destination twice. Clear has the same confirmation. The right button targets a whole scene. |
| Files | Save to one of eight slots on top. Type up to twelve characters on the R66 keypad. OK saves. Replacing a slot requires a second OK. The next rows recall a full set or music only with a confirming tap. Music includes tempo, patterns and playing slots. Full includes routes, FX, programs and levels. Macro snapshots, page focus and live gestures stay local. |

The five side buttons launch scenes on Scenes. Elsewhere they follow the view. A light on a single-colour track button in Clip Stop means playing, blink means queued, dark means stopped or empty. The corresponding RGB playing clip pulses in its part colour. Pending changes blink. Non-part pages use colours by purpose. The locally driven octave indicators follow Jill’s hardware observation. See [the emulator protocol](../PROTOCOL.md) and [Akai’s single LED table, p. 6](https://cdn.inmusicbrands.com/akai/attachments/APC%20Key%2025%20mk2%20-%20Communication%20Protocol%20-%20v1.1.pdf#page=6).

## Real controller from the browser

Use Connect MIDI on a supported secure browser origin. Select mk2 port 1 for keys, port 2 for panel input and port 2 for panel light output. A guest input is optional. Only explicit connections send feedback. Disconnect all releases notes and clears the hardware lamps. No SysEx, microphone or serial permissions are needed. Browser slots use localStorage when accessible and remain in RAM otherwise. The offline file and hosted page can have different storage.

## Board preview

**Wait for hardware commissioning.** This is a standalone firmware image. Installing it replaces the previous firmware and its eight save sectors. Use the exact target and an approved power path. The current [bench handback and USB constraints](../../../labs/environment/BENCH.md) in the primary checkout apply. The proposed hub has no APC load qualification. Do not assume it can power the controller.

On a separate stock target, hold BOOTSEL while connecting native USB, release it and copy the matching UF2 to the ROM drive. No controller is needed for a first check. The PC-facing device offers a stereo 48 kHz USB audio capture stream, four MIDI cables, serial and a read-only APCLIVE drive. Monitor the USB capture stream and send notes on the first MIDI port to play Lead. The other MIDI inputs are panel, keys and guest in that order. Host playback audio is discarded. The drive’s START.HTM opens an independent offline copy of the web player. It does not mirror a board session.

For direct play the firmware uses the separate PIO USB host on GP16/17 as in R50. It matches the mk2 VID/PID 09e8/004e and both cable pairs. The first other MIDI input can play Guest. Standard single-port Picos need a suitable external host interface for a direct APC. Native USB remains PC-facing. The old native-host board C is not involved.

USB serial accepts INFO, STATS, PANIC, REBOOT and BOOTSEL on individual lines. The foreground feeds a four-second reboot watchdog while the music core advances. A watchdog reset requests ROM recovery. Reconnect and verify these before relying on an unprobed board. Saves program a dedicated 4 KiB sector inside the application image per slot on explicit OK. Flash work can interrupt audio or USB traffic. A failed checksum rejects the slot. There is no redundant sector or SD write. Save while stopped and keep important material elsewhere.

**Optional R9 line output on the WeAct build only.** Default off on every boot. Only after the fitted stereo DAC and shared clocks are verified, issue LINE ON or LINE OFF over serial. Without a computer, stop transport and open Macros. Hold Shift and tap the rightmost pad of the fourth row. Within three seconds tap the blinking leftmost pad of that row with Shift held. Shift + the rightmost pad again disables line out. GP18 and GP19 supply clocks, GP22 carries stereo data and GP20 is held low. The speaker and microphones have no playback or capture path here. This output is compiled and its control gesture is tested in simulation. Electrical behaviour, timing, recovery and audio quality on the new rig remain unverified.

## Reproduce

From labs/apc-emulator in the lab environment, run the following.

```sh
make live
make serve
# In another terminal while port 8103 is serving
make check-live
make check
make live-firmware
```

With a pre-existing server, omit make serve. LIVE_URL overrides the hosted test address. The Pico build consumes the local Pico SDK, Arm toolchain, R50 descriptor and drive helpers, the WeAct R80 board header and the two pinned source trees in PROBE_CACHE. See [pico.sh](pico.sh). It does not access devices.

The same portable [panel](panel.hpp) and [music owner](music.hpp) compile for native tests, Emscripten and all three boards. The engine reuses the stock MIDI patchbay and Sequencer, R68 kit generator and R66 keypad. A bounded stereo mixer, eight compact timbres, sixteen melodic voices and fixed effects support this trial. It is independent of Studio, TDM, Lua execution and SD sample loading. Shift + Record is reserved. The 25-key browser component preserves the [GridPico MIT notice](../GRIDPICO-LICENSE).

Native address and undefined-behaviour sanitizer checks include both step views, stop, cancel and relaunch, editing, effects, all four drum layouts, controls, recall, corrupted snapshots, focus release and output arming. The native and WASM 10-second renders at 48 kHz matched across 480,000 stereo frames with no clipped samples. The browser checks use muted Chromium, synthetic MIDI ports, touch and keyboard. Image validation compares the actual UF2 blocks with the linked binaries, checks the board family and save region, and locates the offline player in every binary. These tests do not measure USB scheduling or CPU deadlines on a board.
