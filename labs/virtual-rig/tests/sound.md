# Listening checks

Run `make check-sound` from `labs/virtual-rig` with the build tools listed in the [workbench instructions](../README.md), Playwright and its Chromium installed. The test starts temporary servers on loopback and closes them afterward. Run `node tests/sound.cjs --live` to repeat the 15 Labs checks against the running service on port 8106.

| Environment | Cases | What plays |
| --- | ---: | --- |
| Labs workbench | 7 | Rig, APC, Sequencer, Patchbay, Mixer, Players and a player editor use the current rack. The editor cycles through all ten programs. |
| Original three tabs | 3 | Controller sends the phrase, Sequencer replays it and Synth plays it locally. |
| MIDI room | 2 | Session and remote surface can each listen to a phrase. |
| Rehearsals and patch views | 3 | Stack plays A’s return. Frame plays the selected track. Patch views follows the live stereo mix. |
| Standalone room | 2 | Both room roles use the local runner. |
| Offline files | 3 | Open Stack, Frame and Patch views directly with network access disabled. |
| Gallery | 11 | Run the gallery navigation rewrite over the seven workbench cases, three original tabs and Stack. |

The browser runs muted with audio input and output disabled. A silent Web Audio sink and a zero gain isolate the analyser from playback. The test blocks requests for device access. It checks for zero audio contexts before opt-in, a nonzero digital signal after **Enable sound**, and a disconnected, zeroed output after **Mute sound**. It also checks cancellation during startup and layout at widths of 320, 390, 768 and 1220 pixels.

On all 15 Labs paths a second page acts as another lab on the same origin. Both pages read and write `minimidi.sound` using only `on` and `off` for valid choices. Check that the first gesture produces a signal after restoring `on`, that neither load nor storage events play audio, and that remote mute disconnects the output. The tests also cover a restored page, invalid and cleared values, and denied storage access.

The full run exercises two Stack scores across six faults each and ten Frame scenarios. It compares one selected Frame track sample for sample with its WAV export. In Patch views, cutting all Main R cables silences only that channel.

Each hosted page has one header link around the symbol and wordmark. Enter and a click on the symbol both reach the expected menu URL. The test substitutes a local response for that destination. A detached HTML file has no site menu. The tests cover the Labs listener and the gallery layout locally. They do not measure perceived loudness, test the external sign-in proxy or exercise physical devices.

Digital peaks and screenshots are in `build/sound-test/`. The full and live reports are `checks.json` and `live.json`.
