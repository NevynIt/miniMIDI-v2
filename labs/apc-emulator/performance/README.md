# APC Live

[Play in the gallery](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/) · [One HTML file](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/APC-Live.html) · [WeAct RP2350B](../artifacts/APC-Live-weact_r80.uf2) · [Pico 2](../artifacts/APC-Live-pico2.uf2) · [Pico](../artifacts/APC-Live-pico.uf2)

Jill’s direct interface trial, 21 December 2026. The bench is being rebuilt. The native and browser runs and the UF2 checks are offline. There was no flash, physical port enumeration, webcam or sound test on a board. This work opens no queued round.

## Play four strengths of one drum

[Open Play directly](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/?v=13#pads) or tap **Shift** alone and then the sixth pad across the top. The bright pad in the top row marks the kit. Press the first right-side button for eight drums. Each block of four keeps its drum colour. In the first red block, play the bottom pair left to right, then the top pair left to right. A held pad turns white and returns to its own brightness on release.

| Corner | Hit velocity | LED setting | Red kick feedback in hex |
|---|---:|---:|---|
| Bottom left | 32 | 10% | `90 10 05` |
| Bottom right | 64 | 25% | `91 11 05` |
| Top left | 96 | 50% | `92 18 05` |
| Top right | 127 | 100% | `96 19 05` |

Jill found that the previous 50%, 65%, 75% and 100% levels were hard to distinguish within the blocks on her APC Key 25 mk2. She tried the wider spacing on her controller through the web player and reported a clear improvement. The percentages describe the MIDI settings. The screen preview and the physical lights can still differ. The note velocities and sounds are unchanged.

The next three right-side buttons select 32 single sounds, 16 pairs or eight blocks with two layers. In the last two layouts hold the selected kit to reach the louder layer. The kit lamp pulses during the hold. In 16 × 4 the four levels span both layers. In 8 × 8 each layer uses the full brightness range for its four different strengths. The step editor's brightness choice is independent of Play.

## See octave or velocity in the lights

[Try step brightness](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/?v=13#brightness) opens Reed with octave brightness. The normal player starts at uniform brightness. In **32 steps** release the pads, then use the top two buttons to the right of the grid without Shift. The active button glows green. Press it again for uniform lighting. In the guided web view the **Step brightness** menu does the same thing.

| Right button | What to try | What changes |
|---|---|---|
| First, Clip Stop | Compare Reed steps 1 and 9 | D4 and D5 are both yellow. The higher D is brighter. |
| Second, Solo | Select Kit using the top left pad | Step 1 alternates a bright red kick at velocity 115 and a softer yellow hat at 55. Each hit has its own level. |
| Lit button again | Return to Reed | Both Ds are equally bright. |

Octave groups use five levels. C2 and below use 10%, C3 uses 25%, C4 uses 50%, C5 uses 75% and C6 and above use 100%. Each band runs from C through B. Drum keys select sounds, so Octave leaves Kit at its usual brightness. Velocity uses all seven levels. Velocities 1–18, 19–36, 37–54, 55–72, 73–90, 91–108 and 109–127 select 10%, 25%, 50%, 65%, 75%, 90% and 100% respectively. These are nominal controller levels. The earlier camera check observed increasing or equal brightness and did not calibrate physical light output.

All notes in the opening Reed phrase have velocity 85. To compare velocity on one pitch, hold an empty step and gently strike middle C. Repeat on a different step with a harder strike. With a virtual keyboard change **Virtual key velocity** before each new strike. This has no effect on a physical controller’s own strike velocity.

The setting follows you between both editors and stays local to the session. No note, velocity, saved set or audio parameter changes when you switch brightness. Holding keys temporarily shows search results. The playhead stays white. When a Kit step is held, the side buttons still audition its hits. Shift still selects the printed track modes.

The firmware uses palette Note On messages on the panel port. In hexadecimal, `92 18 0D` lights pad 24 yellow at 50%. `94 18 0D` changes the level to 75%. The status byte carries the lighting behaviour, the note chooses a pad and the MIDI velocity byte chooses its colour. No SysEx is needed for APC Live.

### Play with or without labels

**Show labels** in the header displays step numbers, notes or drum roles, recorded velocities, encoder assignments and values. Switch it off for the physical layout, printed legends and lights. The digital readouts, computer-key legends, extra pad markings, hover labels and page controls disappear. The relative encoders have no position marks in either view. Tap Shift alone to change pages. The label choice follows page changes and is remembered when browser storage is available.

## Find the same note in two octaves

[Open Reed in 32 steps](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/?v=13#notes). On the APC, tap **Shift** alone, press the fourth pad in the second row, then the third pad in the top row. The green selector identifies Reed. The four rows underneath show the music, with a colour for each of the twelve notes.

1. In the opening pattern hold **D4**, the white key just above middle C (computer W). Steps **1 and 6** stay bright yellow. Steps **9 and 31** pulse yellow for D5. Other notes dim. The selector stays green.
2. Hold F4 as well (computer R). Step 3 lights turquoise. Release D4 while keeping F4 held. Only F4 and its other octaves remain highlighted.
3. Release the keys. Hold Shift and tap steps 1 and 9 in turn to hear the octave jump without changing the melody. The white playhead returns during playback. The bottom side button returns to the Steps overview, where each melodic column keeps its instrument colour until inspected.

| White key | Colour and APC index | Black key | Colour and APC index |
|---|---|---|---|
| C | Red 5 | C♯ / D♭ | Orange 9 |
| D | Yellow 13 | D♯ / E♭ | Lime 17 |
| E | Green 21 | | |
| F | Turquoise 33 | F♯ / G♭ | Sky blue 37 |
| G | Blue 41 | G♯ / A♭ | Indigo 45 |
| A | Violet 49 | A♯ / B♭ | Magenta 53 |
| B | Rose 57 | | |

Colours follow the recorded MIDI note before effects, across all seven melodic parts. The demo generator uses a few fixed intervals. The set has no tonic or scale setting, so transposing a melody changes its colours. The 12-entry lookup adds no saved state. Kit keeps its drum roles.

To replay the LED check from startup, tap panel notes 98, 27 and 34, then send MIDI note 62 on the keybed. Expect steady yellow on panel notes 24 and 29 (status `96`, colour `0D` in hex) and pulsing yellow on panel notes 16 and 6 (status `99`, colour `0D`). Unchanged lamps need no new packet. The muted browser replay checks both the physical input path with simulated Web MIDI ports and the virtual keys. Native tests cover all 128 MIDI pitches on every melodic part, the octave bands and all 127 nonzero velocities. Browser checks cover panel and web brightness changes, hidden labels, touch, keyboard and packet values. Physical hue separation still depends on the controller.

## Play a drum pattern on the APC

From startup, tap **Shift** by itself. Press the fourth pad in the second row to open **32 steps**. Press the top left pad for **Kit**. These controls need only the mk2 keys, pads and lamps. The [simulator shortcut](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/?v=13#kit) starts here with labels hidden unless you have saved a display preference.

1. Find the first pad below the instrument row. It alternates red and yellow. Hold **Shift** and tap the pad. You will hear the kick and hi-hat together at their stored velocities, even with playback stopped.
2. Hold that step by itself. Two green side buttons light. Press the first for the kick and the second for the hat. The step shows that sound's colour while its side button is held. Release the step. Hearing either hit leaves the score intact.
3. Hold the same step and strike B4. The rim joins the kick and hat. Repeat B4 while holding the step to take just the rim out. On a centred APC B4 is the last white key before the high C. The computer shortcut is U.
4. Hold **middle C** (Q on a computer). Kicks on steps **1, 9, 17 and 25** stay bright red. Try the lower E (computer C). It is another kick, so the same four steps pulse red. Unrelated hits dim. Hold middle C and D at once to find both the kicks and the hats. Release D and just the kicks stay bright.
5. The selector shows the most recently pressed key still held. Tap a step to add or remove just that sound. Tapping a pulsing step adds the new variation alongside the existing one. Repeat to take it back out. Searching by itself never edits a step.
6. A short tap on an empty step places the last chosen pitch at velocity 96. A short tap on an occupied step clears the **whole step**. Hold for more than half a second to inspect without editing. Up to four different hits share a step. Four blinking side buttons mean an extra hit could not fit.

| Sound family | APC colour | Palette index |
|---|---|---|
| Kick | Red | 5 |
| Clap / snare | Blue | 41 |
| Hat | Yellow | 13 |
| Rim | Violet | 49 |
| Tom | Green | 21 |
| Bell | Pink | 56 |
| Wood | Orange | 9 |
| Crash | Turquoise | 33 |

All variations of each family use the same hue in Play, Steps and 32 steps. A single hit is steady. Multiple hits cycle every 400 ms even when stopped. Adjacent variations of the same colour also use brightness. The white playhead takes priority during playback unless the step or key is held. An exact match takes priority over a related variation. When several held keys match the same position equally, their colours alternate. The green buttons count hits independently of hue.

The bottom side button changes between both step views. In the overview the bottom row selects the beat. In 32 steps the top row chooses the part. Drum notes share one Kit instrument, clip and mixer strip. Every hit has its own pitch and velocity. Changing a pitch never changes other steps. See [the Circuit Tracks comparison](CIRCUIT-DRUMS.md) for the gestures we kept and the changes Jill requested.

The keys play the selected part in **Voice, FX and both step views**. **Play** directs keys to Kit. On other pages the ordinary Keys patch applies. These gestures never rewrite the saved patchbay. A key release returns to its original instrument even across page changes. Sustain follows held notes. Guest and USB keep their own routes, including when simulated with Play as. The audio mixer, mutes and monitor still apply. The selected part is available even with its sequencer cable disconnected. Reconnect Seq to hear pattern playback.

In either step view, holding a step and playing a key sets a melodic note. The other press order works too. With Kit, the same gestures add or remove that individual sound. Notes entered this way keep the strike velocity. Quantized recording replaces a repeated hit at the same position, retains other simultaneous sounds, and keeps the first four if a fifth arrives. Copy, paste and clear operate on all hits of the selected step or clip. Pasting into a melodic part takes the first note.

### LED replay for commissioning

The native test goes through the same MIDI event handler and USB packet builder as the Pico. Start with a new set and stopped transport. Tap panel notes 98, 27 and 32 in order. The expected USB-MIDI packets on panel cable 1 are in hex. The panel uses palette messages for brightness and pulse. No browser timer or SysEx is required.

| Action | Expected feedback |
|---|---|
| Observe step 1 for 800 ms | `19 96 18 05` and `19 96 18 0D` alternate every 19,200 rendered frames at 48 kHz |
| Hold MIDI 60 with velocity 96 on the first input | Step 1 holds red with `19 96 18 05`. Step 9 holds red with `19 96 10 05` |
| Release 60, hold 52 or 68 | Step 1 and step 9 pulse red with `19 99 18 05` and `19 99 10 05` |
| Release all keys | The kick and hat alternate again |
| Observe step 5 | `19 96 1C 29` stays blue |
| Hold step 1, panel note 24 | `19 90 52 01` and `19 90 53 01` light the first two side buttons |
| While held, press the second side button | Step 1 holds yellow while the hat sounds alone |
| Release the step | Both side lights return to dark. The colour cycle resumes |

The starting phase depends on elapsed render time. On the board, the LED scan samples state approximately every 12 ms and transmits only changed packets. USB scheduling, the physical hues and the feel of the interval still need a real-controller check.

## Play the band

1. Enable sound and press Play. The initial MIDI patch connects the keybed to green Reed. In the browser click Enable keyboard, then play Q, E and T. Play as lets you try the Guest and USB inputs with the same virtual keyboard.
2. Open Scenes. Choose a populated slot in the green column, or press a button to the right for the whole row. A blank slot lets the previous part continue. Shift + pad selects without launching. Launching from rest also starts the transport with the other enabled parts.
3. In Clip Stop mode press the button below Reed. While it blinks, a second press cancels. Once dark, the same button restarts Reed from the beginning on the next bar. The other tracks keep playing. The browser labels the next action with ■, ▶ or … and shows an empty track with a dash.
4. Go to Steps. The four rows are one beat divided into sixteenths. The last row chooses among eight beats. Hold a step and strike a key to enter a note. Shift + step plays it without editing. The lowest right button switches to 32 steps for one track. In this view the first row picks the part. The four remaining rows read left to right. Shift + left or right changes the pattern you are editing. Changes in either view share the same score.
5. Press Shift alone for the chooser. Tap a destination or press Shift alone again to cancel. A shifted panel action uses the printed shortcut and consumes the gesture. Opening a page leaves the musical routes alone.

## Controls

| Gesture | Result |
|---|---|
| Shift + right button | Choose Clip Stop, Solo, Mute, Rec Arm or Select. Release Shift, then press under a track. The choice persists across pages. |
| Shift + bottom 1–4 | Move the focused row or part. In Steps change beat or pattern. |
| Shift + bottom 5–8 | Volume, Pan, Send or Device. Repeat Send for X and Y. K8 stays Main. Hold Shift while turning to adjust by one. Device includes level and pan for the eighth part. |
| Play, Record, Stop | Play pauses or resumes. Record writes to the armed part on instrument pages or connected armed parts on patch pages. With no arms it arms the selected part, or Kit in Play. Quantized to sixteenths, with one note per melodic part and up to four Kit hits. Record again to end. Stop rewinds and ends recording. Shift + Stop silences the engine until Play. |
| MIDI and Audio | Tap to toggle a cable. Shift + pad inspects the route. Columns keep part identity. The Seq row gates each part’s own score. A MIDI rewiring or insert change retires sounding voices to avoid stuck notes. |
| Mixer | Same matrix as Audio. Pads select without changing cables. The first three side buttons monitor Main, Cue or Print. X and Y feed separate short delay returns to Main. |
| FX | Select a part and port. Set one source effect on row 3 and one destination effect on row 4. Dry bypasses the source effect for this cable alone. Counts show the scope of shared edits. |
| Play | Row 1 picks one of eight kits. The top four side buttons choose 8 × 4, 32 × 1, 16 × 4 or 8 × 8. Hold the selected kit to reach the louder layer of the last two layouts. Blocks group sounds, brightness shows strength. |
| Voice | Pick a part then a program. Rows 3–5 control tone, attack and release of the melodic parts. Incoming CC 7, 10, 73, 72, 74, 91 and 93 drive level, pan, attack, release, tone and the two sends. Program Change selects modulo eight. |
| Macros | Row 2 captures a snapshot of strips, patches, FX and kit in RAM. Row 1 recalls. Row 3 selects the program. Tempo uses a row of white pads, with the current preset bright. These snapshots are session-only. |
| Edit | Open from Steps or Scenes. Copy, then tap a source. Reopen Edit and pick Paste, then tap the destination twice. Clear has the same confirmation. The right button targets a whole scene. |
| Files | Save to one of eight slots on top. Type up to twelve characters on the R66 keypad. OK saves. Replacing a slot requires a second OK. The next rows recall a full set or music only with a confirming tap. Music includes tempo, patterns and playing slots. Full includes routes, FX, programs and levels. Both loads include the complete Kit steps. Macro snapshots, page focus and live gestures stay local. |

The five side buttons launch scenes on Scenes. Elsewhere they follow the view. A light on a single-colour track button in Clip Stop means playing, blink means queued, dark means stopped or empty. The corresponding RGB playing clip pulses in its part colour. Pending changes blink. Non-part pages use colours by purpose. The locally driven octave indicators follow Jill’s hardware observation. See [the emulator protocol](../PROTOCOL.md) and [Akai’s single LED table, p. 6](https://cdn.inmusicbrands.com/akai/attachments/APC%20Key%2025%20mk2%20-%20Communication%20Protocol%20-%20v1.1.pdf#page=6).

### Scope and saved sets

The 64 drum choices are eight variations of the eight R68 percussion voices. C2 through D♯7 select choices 1–64. The mapping repeats outside that range. The fresh demo plays MIDI 60–63 (C4 through D♯4). These are a different tuning of the four starter voices so all four are on the centred keybed. Existing sets keep their original pitches. For the older starter kick at 36, press Oct − once from centre, then hold the lowest C. The keyboard replaces the sample pads of the reference. This trial uses synthesized sounds, a shared Kit strip and quantized sixteenths. It omits sample import, separate drum mixer strips, Expanded Note, probability and microsteps.

A saved set occupies 3,696 bytes. The loader accepts the original 2,732-byte sets and resolves any references from the short-lived four-track trial into fixed hits. Notes outside MIDI 36–67 can sound different because the former 32 sounds now span 64. Saving replaces the selected slot with a format older players cannot read. Existing sets stay untouched until explicitly saved.

### Drum roles in the instrument definition

[Kit](kit.lua) assigns a role to each of the 64 sounds, indexed by tuning and voice. The same sound keeps its role if another kit places it under a different key. The panel uses the role to choose the pad colour. The patchbay, synthesizer and step editor continue to use the original MIDI pitches and velocities. Roles describe the unprocessed instruments before any MIDI effects.

[The Lua exporter](roles.lua) runs on the control computer during preparation. The build packs the default definition into the firmware and web player. To change only the roles without reloading the instrument, export a replacement from a trusted local Lua definition. [Second kick](second-kick.lua) changes the role of the fourth tuning’s tom. Hold E4 (computer E) after loading it into the starting kit. You should hear the same tom and see the kick steps pulse red. The first command makes the example and the second exports the original.

```sh
bash performance/roles.sh performance/second-kick.lua > second-kick.roles
bash performance/roles.sh > factory.roles
```

With a local Lua 5.4 interpreter, `lua performance/roles.lua performance/second-kick.lua` prints the same record. Run these commands from the directory containing `performance/`.

- Stop transport. In **Control guide → Kit configuration**, load the exported file. In the board build the existing USB serial console accepts the same line, `ROLES ` followed by 64 digits in tuning order. Await `OK ROLES` before sending another. Playing or recording returns `ERR STOP`. Malformed data and a pending transfer return `ERR ROLES` and `ERR BUSY` respectively. The board path is compiled and awaits commissioning.
- The player accepts only the 70-character data record. Lua runs off the audio path on the host. A role is the zero-based row of the colour table. The packed map occupies 32 bytes once per instrument. The Pico reserves a separate 32-byte staging map for transfer between cores. The musical owner switches the complete map between blocks. Failed loads preserve the previous map. No APC gesture changes roles.
- Role edits belong in the instrument’s Lua file. Loading another set keeps the current instrument definition. A session override lasts until the player reloads or the board restarts. Packs should carry the definition with the instrument. Set size stays at 3,696 bytes with no extra data per step.
- The native test checks the role of every MIDI note in all eight kits and compares 48,000 stereo frames sample for sample with the new role and the factory role. Both renders match.

## Real controller from the browser

1. Use one visible tab on a secure browser origin with Web MIDI. Choose **Connect MIDI**. Check mk2 input 1 for Keys, input 2 for Panel and output 2 for Panel lights. On systems with MIDIIN2 and MIDIOUT2 use those for the panel. Leave Guest off unless using a separate instrument. A clearly named mk2 pair is suggested automatically. **Use selected ports** opens them. Check for **APC linked** and enable sound.
2. Hold middle C. The virtual key should depress and both grids should show the four red kicks. Hold Shift on either APC and tap a step on the other to hear it. Each key or panel button stays held until both sources release it. K8 and the on-screen Main control adjust the same level.
3. Tap physical Shift alone, then the fourth pad from the left on the top row. **Scenes** opens on screen. Press the second side button to launch row B. Choose the third side button on screen to queue row C. Check that the clips blink while queued, then pulse on the downbeat. Press Stop All Clips on either side.
4. **APC linked → Disconnect all** releases the controls and clears the lamps. A lost input releases held notes. Only light commands go to the APC. The physical unit cannot move its keys or knobs in response. Octave changes stay local on each keyboard. Match their ranges to see the same notes. The host can send the same pulse mode to each grid. The two animation clocks are independent.

No SysEx, microphone or serial permissions are needed for Web MIDI. Browser slots use localStorage when accessible and remain in RAM otherwise. The offline file and hosted page can have different storage. The muted browser replay uses simulated inputs and checks outgoing LED packets. The physical comparison above used the browser and a controller on a laptop. USB host operation on a Pico remains unverified.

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

The same portable [panel](panel.hpp) and [music owner](music.hpp) compile for native tests, Emscripten and all three boards. The engine reuses the stock MIDI patchbay and Sequencer, R68 kit generator and R66 keypad. A bounded stereo mixer, eight compact timbres, sixteen melodic voices and fixed effects support this trial. The player runs independently of Studio, TDM and SD sample loading. The setup helper builds the pinned Lua 5.4.8 host tool from the sibling Lua lab archive. No interpreter is linked into the player. Shift + Record is reserved. The 25-key browser component preserves the [GridPico MIT notice](../GRIDPICO-LICENSE).

A sequencer event for each occupied Kit position expands into as many as four hits before MIDI effects. This keeps a fully populated set within the stock sequencer capacity. Tests compare rendered Shift previews against the same individual pattern through wet and dry MIDI taps for Kit, Reed and Pad. Native checks also exercise overlapping drum hits, both hold orders, short and long presses, live velocity, save migration and held notes across page and part changes.

Native address and undefined-behaviour sanitizer checks include both step views, stop, cancel and relaunch, editing, effects, all four drum layouts, controls, recall, corrupted snapshots, focus release and output arming. The native and WASM 10-second renders at 48 kHz matched across 480,000 stereo frames with no clipped samples. The browser checks use muted Chromium, synthetic MIDI ports, touch and keyboard. They check simultaneous input, changing direction between the real and virtual controls, missing input cleanup, panel-only feedback, queued scenes, configuration reload and rejection of bad records. Image validation compares the actual UF2 blocks with the linked binaries, checks the board family and save region, and locates the offline player in every binary. These tests do not measure USB scheduling or CPU deadlines on a board.
