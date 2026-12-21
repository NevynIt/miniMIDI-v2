# R116 · Play locally, follow Alpha or edit a strip

[Open APC Live](https://ai.dweomyr.it/minimidi/virtual-rig/r116/) · [Save the standalone page](https://ai.dweomyr.it/minimidi/virtual-rig/r116/STAGE.HTM) · [Device interface](PORTS.md) · [Rehearsal results](results/play.json) · [Browser and link checks](results/browser.json) · [Checksum](results/SHA256.TXT)

The same 388,860-byte file runs from disk or under Virtual Rig. Use **Enable sound** and play D4–F4–A4. Start **8 bars** from stopped for four kick strengths, a sustained Reed chord, a two-bar rhythm break and the return. Shift + Stop is global Panic. Release everything and press Play to resume.

| Destination | What changes | What stays independent |
| --- | --- | --- |
| Play locally | The actual APC Live panel drives its own WASM player. Voice selects a part on the top row. Kit opens the velocity pads. | No USB permission, port discovery or board commands. |
| Follow Alpha | Keys, pads and knobs operate the selected destination. The panel paints only returned lamp messages. | The simulated APC and the browser have separate key and pedal ownership. |
| Edit a strip | Select any of eight instruments. Tone, Volume, Pan, X and Y use absolute 7-bit changes with a base revision. The mirror is read-only. | No note, focus, page, patch cable or transport command comes from strip selection. |

**Alpha starts as a labeled simulation.** The offline player and the Alpha model share code and have separate memory. When leaving a destination, the browser lifts its own contacts and disconnects its monitor. Only one output graph can run. Local rendering pauses while away. The model's clock can keep going after its PC disconnects. The page never opens a microphone or a device audio stream. The shared sound choice is restored silently. For USB the toggle gates this page's MIDI performance. Mute cannot silence another player or stop the shared song.

## Try two players

1. Choose **Follow Alpha**, start **Play** and choose **Hold D4**. The second player releases D4 after 80 model blocks and leaves the pedal down.
2. Choose **Edit a strip**. Select Bell, move Pan and check the APC still shows Reed. Return the inspector to Reed and choose **Race Tone**. K1 moves the real panel value from 74 to 77. A browser edit based on 74 loses. The editor displays 77 from readback. Move Tone to 92 with a new gesture.
3. Choose **Short**. Charlie appears on the active graph only after the agreed block. The extra 125 and 250 ms taps come from the R119 worker. X and Y are separate local effects. Bravo and Delta are unavailable in this fixture.
4. Choose **Drop link**. Check the browser goes dark. **Reconnect** reads the same running set with a new PC generation. The second player's pedal survives. Lift it and return to Follow Alpha. Use the APC Stop button to finish.

The full-page reload starts new in-memory browser players. Drop link keeps the independent fixture alive for the reconnect trial. Timers in a hidden tab can slow this model. It discards excess elapsed time instead of playing a backlog. The displayed control round trip includes the model's 2 ms delay each way and browser scheduling. The live audio queue display excludes output device latency.

## Evidence

- [Deterministic test](play.test.mjs) compared 768,000 frames per player with the R101 eight-bar reference. Both produced stereo PCM16LE CRC32 `2e57a821`, 109 flash strikes and zero dropped events at 48 kHz. The simulated stack uses a three-block alignment of 144 frames. The first 12,288 frames of the Panic check stayed at zero after Record. A fresh Play produced signal.
- The two owners sustained the same D4. After the stale edit and fresh 92, Bell Pan changed to 119 without moving the APC focus or either Reed route. PC session 21 left. The APC retained its gate and pedal for 9,600 more frames, turned Tone to 104 and delivered 55 fresh lamps to PC session 53 on the same Alpha generation 301. A separate interrupted serial write was applied once and recovered by reading 99.
- In the placement test, A and C voted, graph revision 2 took effect at block 316 and the wet peak reached 1,962. R117 votes, capacities, boot IDs and transport are modeled. The actual R119 wet-only worker and R117 mixer process the samples. A stale proposal left the graph unchanged.
- [Chromium checks](browser.cjs) opened the clean file and the hosted copy, verified the controller, muted digital signal, one monitor, denied permissions, blocked storage, cross-tab preference, programmatic and manual releases, lamp timeout and real page reload under pedal. The injected USB outputs received only the browser's own D4 and sustain edges on reload. No channel reset, Play or Stop was sent. The mocked serial port talks to a third independent WASM instance. No browser device API reached a real port.
- The clean file took 28 ms to first eight-strip readback in one run. The temporary server took 36 ms and the lab port 29 ms. These include browser automation and uncontrolled disk cache. In the results, `ready` is milliseconds from navigation to revision 1. Digital peaks are normalized analyser samples before the zero-gain sink. `release` records output ID, status and two data bytes. The serial string records musical operation letters.
- Both local routes served identical bytes on the lab's container address. Tests verified the download, menu link by mouse and Enter, sizes from 320 to 1440 px, and the absence of public source or service endpoints for this page. The MIDI room retains its existing server. External sign-in and hardware operation were outside this check.

## Handoff for R124

Use the [port contract](PORTS.md). Only choose real ports during an assigned device trial. Stock R105 has no PC lamp feed or M1 editing. The R118 overlay adds the musical console. The optional R116 patch adds the tagged return on Panel 1. Test both with the actual USB profile before relying on them. The firmware link is offline only. Real input conflicts, browser permission, cable loss, timing margin and output must be verified on the assigned build. Desktop Web MIDI cannot reliably deliver an edge after a physical removal. Verify device-side lease retirement. A second writer must not take over a busy physical key route.

Start from the [checked HTML](results/SHA256.TXT). Compare the delivered file with a local copy. Start the same kit and eight-bar score from stopped. Require actual returned state and a separate authorized digital signal measurement. Check that moving Bell never reroutes Reed. Disconnect under pedal and reconnect to the same song. Require current lamps, one continuing clock and no duplicate attack. The simulated votes and test USB ports grant no hardware clearance.

## Rebuild

From `labs/virtual-rig` with local Git objects, Emscripten, Node 22, Python 3, GCC, patch and Playwright Chromium available, run

```sh
make check-stage
(cd build/r116 && sha256sum --check ../../r116/results/SHA256.TXT)
make check-hosted
make check-sound
# On an available Virtual Rig port
make serve
# In another terminal, with the workbench running
node r116/browser.cjs --live
```

`make stage` creates only `build/r116/STAGE.HTM` and its build inputs. [engine.sh](engine.sh) extracts the finished R101 player and mk2 component, R100 session patch, R117 mixer, R118 fast link and R119/R120 worker interfaces by revision. R89 supplies the independent view principle and R94 the conflict rule. The controller retains its GridPico license. The R99 embedded bank, fonts, licenses and render engine travel in the file. [native/link.sh](native/link.sh) is an optional RP2350 link comparison. It requires the pinned R105 USB source caches and Pico SDK. No build step installs firmware.
