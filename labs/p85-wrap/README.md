# P85 Wrap

Open [P85 Wrap in Labs](https://ai.dweomyr.it/minimidi/apc-emulator/p85-wrap/) or download [the standalone player](web/index.html) and open it in Chromium. Choose **Enable sound** at low volume. Try bass below C4 and reed above it. Select Upper, turn on Arp, hold C4–E4–G4 and tap the first number after Drums for a kick and snare loop. **Release all** stops the loops, click, pending recordings and notes. Pocket’s Band and Demo have separate transport.

The dedicated page opens Pocket’s P85 tab. The gold line divides the hands. Tap **Commands** or hold the left pedal. Swipe to move between ranges. **Hold next** keeps one key down while you operate another with a single pointer. Press the held key again to release. Buttons also respond to Space and Enter.

## Play Jill’s chart

The full keyboard defaults to MIDI 21–108. Positions follow the same offsets if the first note changes. The guide follows Jill’s original [P85 wrap manual](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref/Keyboards/P85%20wrap%20manual.pdf) and the companion miniMIDI-P85 illustration.

| MIDI keys in Commands | Gesture |
| --- | --- |
| 21, 23 | Choose Lower or Upper for edits. |
| 22, 24–47 | Hold 22 and tap a preset to save both parts. Tap the preset alone to recall split, routing, bank, program, pitch, scale and arp settings. Patterns belong to the profile. |
| 48–71 | Play through edits. The default split is 60. Releases follow the original destination. |
| 72–75 | Hold Output, Channel, Bank low or Bank high. Tap 84–99 for 0–15. Channel 0 means MIDI channel 1. Bank low sets four bits. Three quick taps on 86 under Bank high enter 34 for the upper bits. |
| 76–77 | Step program down or up. Both reset to 0. Two quick taps move 16 from the starting program, three move 32. |
| 78–82 | Reset transpose, then −12, +12, −1 and +1 semitone keys. |
| 83, 84–95 | Hold Scale and select five flats through six sharps, in fifths. Try 90 for G major and play F4 to hear F♯4. White keys follow the signature, black keys stay chromatic, then transpose applies. |
| 96, 97–100 | Toggle the hand’s arp. Tap a slot for ascending, descending, bouncing or alternating octaves. Hold to replace a slot. |
| 101 | Toggle drum mode. It takes over 21–100, with GM percussion on 27–87 and the unassigned positions silent. Tap 101 again to exit. |
| 102–106 | Tap each loop to start or stop it, or hold to record. Several loops can run together. |
| 107 | Tap for click. Hold and play 102–106 for 60, 80, 100, 120 or 200 BPM. While holding 107, tap 108 to store the pulse or tap repeatedly to set tempo. |
| 108 | Hold and play 102–106 for 7/8, 4/4, 6/8, 3/4 or 2/4. Press several together for layered pulses. Toggle beat accents with 84–90. Hold 108 alone and release to recall a stored pulse. |

**Recording choices.** Hold a slot for 450 ms, play and release the slot. The first hit starts one bar of sixteenths at the current tempo. Later hits wrap around the bar. The first selected meter sets its length. Empty takes keep the old pattern. Arps replay the recorded intervals relative to each held note. Drum takes keep GM numbers and velocities. Loops use the hand selected at launch. Quick taps are less than 320 ms apart. These timing, recording and accent gestures fill gaps in the chart.

## Controllers and outputs

Choose **Connect MIDI** at the top of the P85 tab in Chrome or Edge over HTTPS or localhost. Allow MIDI access. A single input connects automatically. With several inputs, choose the keyboard from the list. Only bind an output if you want to send MIDI.

The small keyboard shows the entire configured range even when the larger touch keyboard is scrolled. Green shows held keys, amber shows notes retained by sustain. The readout shows the last key, channel, velocity and pedals. Turn off **Play through Wrap** to mirror the physical input silently in the browser. Enable it and choose **Enable sound** to play Pocket. **Disconnect MIDI** clears active notes and output bindings.

Under **Controller & MIDI ports**, set the key count, lowest MIDI note and pedal CCs. Set the split under **Voices, split & pulse**. Defaults are sustain 64, modifier 67 and optional Pocket record 66. With zero or one pedal, hold the highest key for 450 ms to latch Commands. A short tap plays on release. Press Lower and Upper together to exit. Profiles save locally by Pocket USB vendor/product ID or Web MIDI input ID. Use a named profile for a changing browser ID or touch setup. A blank name returns to device settings.

On 25–87 keys, the fifth key cycles Tone, Routing & arp, Rhythm and three preset pages. The first five and last eight positions carry controls, leaving at least 24 musical keys from 37 keys up. Scale uses the first five and last seven choices. Numeric entry uses the last eight plus Page for 8–15. With Meter held use the first four accents, adding Page for 5–7. In drum mode the first two keys shift the GM range. Labels and ticks work without lights. Optional simulated lights show voice colours, orange commands, gold selections or altered notes, and red recording.

Output 0 uses Pocket’s eight sounds, rotating their order per 16 programs. Output 1 translates GM percussion to Pocket kit approximations. Outputs 2–15 emit bank select, program, pedal and note messages. Bind each to a Web MIDI destination for this session. Unbound slots show **Sim** and feed the monitor only. Drum mode uses external channel 10. The full 14-bit bank and channel apply to external destinations.

## Run and verify

From this directory, the committed page runs directly. To rebuild with Python 3 and test with Node 22, Playwright 1.51 and Chromium, run

```sh
python3 build.py
node test.cjs && node performance.cjs
node lights.cjs && node browser.cjs
node render.cjs take.wav
python3 serve.py
```

Open [the local preview](http://127.0.0.1:8155/minimidi/apc-emulator/p85-wrap/). Port 8155 is a staging preview only. The offline index links back to this player. The authenticated server supplies its own index at `/minimidi`.

The model tests use a virtual clock for chart data, all 64 key counts, pedal combinations, routing, releases, presets, recordings and layered pulses. Chromium exercises the simulated strip, actual AudioWorklet, mock Web MIDI and USB bridge, reconnects, screen widths 320–1280 and both index link actions. The 12-second stereo render uses Pocket WASM at 48 kHz. The reference run produced 129 attacks, a peak of 10,369 / 32,768 and a silent last 250 ms.

**Integration.** The player reuses Pocket `551788e` with its notices. The build refreshes the same three marked inserts from the packaged page when that Git object is unavailable. For Pocket and Android packaging, use `wrap.html`, `wrap.js` and `wrap-ui.js` together with Pocket’s existing packer. The native bridge provides identified input and local sound. External transmission here uses Web MIDI. Native MIDI output and anonymous native USB inputs would require bridge work. No APK, physical devices or hardware strip were tested. Browser timing uses a foreground timer and can drift under load.

## Labs publication

The APC Labs menu links to `/minimidi/apc-emulator/p85-wrap/`. The existing APC server on port 8103 serves the standalone page from `web/p85-wrap/index.html`. The page is a copy of the dedicated player built in this checkout. Chromium followed the menu link on the running origin, found 88 keys, measured Beat 1 audio and stopped playback. The external sign-in flow was outside this check.
