# Virtual Rig integration handoff

19 December 2026 · `labs/virtual-rig` · local browser, port 8106

[Workbench](rig-home.png) · [APC step editor](rig-steps.png) · [Stereo performance](performance.wav) · [Browser data](integration.json) · [Background run](background.json)

This integration follows Jill's direct request after the completed [R10 experiment](../R10.md). No additional numbered round, hardware claim, host configuration or publication is involved.

## Where the parts meet

- The [shared session](../web/session.js) owns five player identities, their input masks, strip settings, capture cable, Panic latch and tab membership. A player survives closing its editor. Reusing the slot generates a new identity. A worker heartbeat expires missing tabs after 15 seconds of inactivity while the browser is running.
- The [APC component](../web/apc-key-25.js) is the APC lab's R09 implementation from `eb2dd74`, including its GridPico attribution. The [four surface scripts](../web/surfaces/) are the APC lab's 19 December handoff from `labs/apc-emulator/web/surfaces`, copied locally for a repeatable, single-origin build. [The controller adapter](../web/apc-controls.js) switches exclusively between performance and labelled editing. It uses no hardware MIDI adapter or second score.
- [The page builder](../tools/pages.py) takes the existing Sequencer HTML, editor JavaScript, fonts and styles from this checkout. The [Makefile](../Makefile) compiles its C++ engine and example grooves. [The score adapter](../src/score.js) replaces the standalone monitor, Web MIDI and reference WAV bounce. It passes each track to the shared rack, keeps the score's event history, and uses the existing editor commands for APC input. The private cue simulator remains in the inspector. Subscribed surfaces get the first 16 steps of all tracks at up to 20 Hz plus updates after edits. Microtiming, repeats and recorded passes survive individual step edits.
- The [matrix](../web/views.js) and [wiring view](../web/wiring.js) adapt the patch controls and diagram in [Patchbay](../../patchbay/web/app.js). The strip layout follows [Studio Perform](../../usb-descriptors/studio/perform.js). Both views and the APC edit the same routing state. Ports carrying notes and CCs are independent of the four audio buses.
- [The bank builder](../tools/instruments.py) assembles nine existing DSP-VM programs using the lab's own compiler, including Studio's Glass Tide. It opens source and channel filters for patchbay routing and derives knob ranges from the original parameter declarations. Strum receives percussion on the second MIDI inlet. [The audio adapter](../src/audio.cpp) loads these images, adds the Sequencer kit, and calls the real [Studio matrix](../../patchbay/studio/mixer.hpp) with two [Duet effects](../../usb-descriptors/engine/duet/vm/src/space.hpp).
- One [AudioWorklet](../web/audio.js) renders all sources on one 48 kHz clock, in 64-frame matrix blocks. This avoids moving PCM between tabs. MIDI triplets carry a target in milliseconds on the performance time origin. The owner maps targets to sample frames and the worklet keeps arrival order for ties. The sequencer retains 24 ms of lookahead and gets a worker pulse with one outstanding request at a time. [The recorder](../web/recorder.js) takes its samples after the stereo master.

The engine and workbench inputs above are in the lab base at `395a49c`. The original three-tab fixture and its separate worker are preserved under [web/three](../web/three/). Local fonts carry their licenses in the bundle. miniMIDI and the embedded sources use the repository's [MIT license](../../../LICENSE).

## Reproduce the checks

Use the [build and serve instructions](../README.md#run-or-rebuild) and Node 22 with Playwright, Chromium and Xvfb from the Labs image. All automated sound runs use a silent browser output. Browser timing, frame totals and the freehand overdub will vary.

| Check | Result |
| --- | --- |
| `node tests/audio.cjs` | All ten programs rendered signal, with single-note peaks from 3,518 to 10,857 in 16-bit samples. Verified sample offsets, hard left and right pan, mute, a scoped disconnect, a 160 ms echo feeding drive and complete silence after reset. |
| `node tests/rig.cjs` | Verified two copies of Prism, reload, removal from another tab, CC independence, routing by matrix and by drag, pad and key feedback, capture, scene changes, overdub replay, Strum's two inlets, meters, solo, return sends, Panic through a handoff, reconnection and closing tabs while sounding. |
| APC control pages | Verified exclusive input, a held step plus Q writing C4, velocity editing, Lanes erasing a step, reverse LED updates from a score edit, tempo, pattern launches, track mute, mixer levels and sends. |
| Recorded master | A real browser download contained 212,864 stereo frames, about 4.43 seconds. Peak 15,764, RMS 3,279. Left and right differed on 212,159 frames. |
| `xvfb-run -a node tests/background.cjs` | In headed Chromium 134, Patchbay was visible with both Sequencer and Mixer hidden. Over 5.1 seconds the audio clock advanced 5.109 seconds, Sequencer advanced 245,347 frames and Patchbay saw 204 trace updates and 119 positive left-meter updates. Panic silenced the mix. |
| Layout and serving | All six page types fit 350, 390, 768, 1024 and 1366 px viewport widths. Both touch on the symbol and Enter on the wordmark reached the index fixture under the Labs prefix. The container address served the six pages, real WASM and score assets. The lab brief stayed outside the served tree. |
| Packaging | The web tree matched an independent source build. The ZIP passed integrity checks and included all web files. |
| `make legacy` | Original worker, browser, replay, disconnect and timing checks remain separate. [Earlier R10 measurements](results.md) describe that fixture. |

## APC after a Labs upgrade

The original demo and integrated rig both used the root `controller.js` URL and exported a function called `controller`. A cached copy of the demo tried to append buttons to the absent `#keys` element. Chromium drew the APC component, then stopped before wiring its MIDI events or lighting any pads. The rest of the rig still worked.

New pages load [rig-client.js](../web/rig-client.js) and [apc-controls.js](../web/apc-controls.js) at distinct paths. The original filenames remain compatibility imports. The worker URL and name are unchanged. Reopening just the APC page rejoins an existing mix.

With port 8106 running, `node tests/rig.cjs --upgrade` serves the three-tab demo at the Labs prefix, retains its JavaScript in Chromium's HTTP cache, then opens the integrated APC at the same origin. On 19 December the original client lit 0 pads and the fixed client lit 32. Q produced stereo signal, pad 0 reached the kit and a labelled Mixer pad set strip 01 to 50. A separate check kept the previous Mixer and Patchbay tabs running throughout the APC refresh.

## Boundaries

Tested in local Chromium with a silent destination. Long background suspension, other browser engines, the external authenticated proxy, speaker latency, MCU memory and physical MIDI remain unmeasured. This is a fixed five-strip Studio mix. There is one live score owner and one audio owner. Changing owner or changing a program cuts its current voices. When a MIDI processor maintains its own internal note table, disconnecting one of its used inputs clears that player's entire local voice state. A normal synth can release the specific source. Program loading occurs on the worklet between render calls, so switching programs under load can interrupt playback. Finish a recording before moving the audio owner to retain the final partial buffer.
