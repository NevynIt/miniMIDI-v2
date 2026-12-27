# Circuit Studio · R200 sample retriggers

[Open on Labs](https://ai.dweomyr.it/minimidi/usb-descriptors/circuit/) or extract Circuit-Studio.zip and open index.html in Chromium. Start with Signal Steps, enable sound and press Play. For the listening test select either or both [Tracks](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) and [Rhythm](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986) ZIPs together without unpacking. Choose a project or Play all. Watch the tail cuts count per scene. Mute keeps transport running. Stop cancels queued playback. A Pack folder also works. Standalone NCS lacks samples. See the in-page guide for native copies and exchange.

## Change and replay

The existing R198 player now defers mixing each sample until it knows the next trigger on that track. The interval ends just before the new hit. A flip to a missing slot cuts the old voice and leaves silence. Other lanes play through. Sample note-offs cannot silence replacements. Loop boundaries carry the pending hit forward. Scene ends still crop tails.

At 48 kHz and 120 BPM the synthetic test uses two-second samples. Lane A hits at 0, 3000 (same-slot microstep) and 7000 (flip), then repeats at 12000, 15000 and 19000. Lane B holds through all 24000 frames. Tracks and Rhythm each matched every expected frame, including a second run with the flipped sample removed. A polyphonic Copper Ladder chord remained independent through all cuts after accounting for the nonlinear master. See retrigger.log.

| Pack | Projects | Scenes | Samples | Tail cuts |
|---|---:|---:|---:|---:|
| Tracks factory |16|183|15548|11083|
| DLR |7|56|5723|2599|
| Shadow Child |8|64|7415|3496|
| Rhythm factory |16|142|21480|15612|

47 projects, 445 nonzero scenes and 193880834 frames. The original timing and note counts match R198. No missing slots. A cut counts a truncated sample interval, including potentially silent padding. It does not measure audibility. Hard cuts can click. Mono mix, estimated pitch and patch rendering, fixed scene boundaries, no mixer automation or effects, no external MIDI audio. 250 default-slot disagreements remain across seven Rhythm projects. No device or listening-fidelity claim. audit.jsonl includes per-scene Float32 PCM digests and per-project metrics. No vendor files shipped.

## Software checks

From labs/usb-descriptors run bash r198/build.sh with the same pinned R198 inputs. For a separate build extract inputs.tar to a directory and set CIRCUIT to it. Use the official ZIPs named Tracks.zip and Rhythm.zip in /tmp/minimidi-circuit. Run node r200/retrigger.cjs and node r200/audit.cjs. Run node r200/imports.cjs to exercise visible file choosers at the serving origin and on disk. Set CHROMIUM for Playwright if needed. Run node r198/browser.cjs, node r198/transition.cjs and node r198/links.cjs for regression coverage.

Muted Chromium with a null sink verified 31, 16 and 47 options, loading feedback, retained selection after malformed ZIP, advancing playback, shared sound, Stop, keyboard routes, simulator, mocked MIDI, native saves and byte-exact phrase returns. The browser queue run shortens playback to 1 ms after rendering each buffer. The transition test uses normal timing. The server on 8111 delivered matching bytes. Public entry returned the expected Access redirect and was not authenticated. This change affects the hosted and portable Studio pages only. R199's historical snapshot and other players remain separate.
