# Virtual Rig · R10

[Listen to the local replay](docs/replay.wav) · [Measurements and limitations](docs/results.md) · [MIDI trace](docs/browser.json) · [Browser checks](tests/QA.md)

Play a C major chord in one tab, record it in a second and hear it in a third. The synth sends green pad lights back to the controller. A single SharedWorker owns the wiring and MIDI timing. All three pages are static and run without internet access.

## Try it

In the Labs checkout run `cd labs/virtual-rig` and `make serve` if port 8106 is free. This runs `python3 -m http.server 8106 --bind 0.0.0.0 --directory web`. Open [the controller](http://127.0.0.1:8106/) locally or use the authenticated Labs path `/minimidi/virtual-rig/`. Use one browser profile and one origin, including the port. A browser with module SharedWorker support is required. Opening the files individually from disk will not share a router.

1. Choose **Sequencer** and **Synth** at the top to open their tabs. In Synth choose **Enable sound** and start at a comfortable level. Switch back using the browser's tab strip. All three cables should read **Active**.
2. On Controller press **Play phrase** or use A S D F G H J K. Mint pad faces show your held keys. Green dots show the synth's independent feedback. Turning sound off keeps MIDI running.
3. In Sequencer choose **Record**, play on Controller, then **Finish** and **Replay**. Recording replaces the previous take. **Reset phrase** brings back the demo. The sequencer passes input straight through while recording. A take holds up to 256 messages within 29 seconds of the first one.
4. Choose **Hold chord** on Controller. Close the Sequencer tab mid-chord. Its two cables go pending, the voices release and the green lights clear. Reopen Sequencer from either remaining page. No notes restart. Release the latch and press again to send fresh music. A duplicate tab can use **Reconnect** after the original closes.
5. Every page edits the same matrix. Try adding **Keys → Voices** to double the three attacks. Cut **Play → Voices** while holding a note to hear a missed release. **Play → Capture** deliberately repeats every 125 ms. **Panic** clears traffic, lights and voices. Remove the return, then **Resume**. A cable edit alone sends no MIDI.

The session lives in memory. Active devices, cable intent, trace and Panic state belong to the shared worker. The take belongs only to its Sequencer tab. Each page's miniMIDI symbol and wordmark link back to the authenticated Labs index. The index lives outside this standalone server.

## Ports and timing

| Page | MIDI output | MIDI input | Local work |
| --- | --- | --- | --- |
| [Test controller](web/controller.js) | Keys `keys` | Pads `pads` | Eight diatonic pads C4–C5, latched C–E–G and timed demo |
| [Sequencer](web/sequencer.js) | Play `play` | Capture `capture` | Pass through, record and replay a timestamped phrase |
| [Synth](web/synth.js) | Lights `lights` | Voices `voices` | 24 triangle voices, local level control, waveform and pad feedback |

These are browser fixtures. R09 was unavailable, so the controller implements just eight keys and a solid green return. The sequencer and synth exercise the transport independently of the other labs. No Web MIDI, WebSocket, microphone, shared PCM, physical devices or firmware participate.

[ports.js](web/ports.js) fixes the directional registry, supported MIDI triplets and starter cables. [client.js](web/client.js) resolves the worker relative to its own module. A same-origin consumer must load that same module URL and worker name. [router.js](web/router.js) admits one live binding per role. Discovery reports the online generations, tab visibility, desired cables, route revision and Panic state. A stale revision cannot overwrite another edit. Other tabs need no opener reference.

| Starter cable | Example hex | Expected result |
| --- | --- | --- |
| Keys → Capture | `90 3C 60` | Sequencer receives C4, velocity 96 |
| Play → Voices | `90 3C 60` | Synth starts C4 if enabled and reports the light |
| Lights → Pads | `96 00 15` | Pad 0 lights green. `80 3C 00` on Keys produces `96 00 00` on Lights. |

Notes accept MIDI 1.0 `8n` and `9n`, including zero-velocity Note On as release. Bytes stay intact. The light port accepts `96 pad value` for pads 0–39. The fixture displays 0–7. The [demo](web/phrase.js) sends 18 messages, beginning with three attacks at the same time and ending at +1860 ms. New phrases start 50 ms ahead. Live keys use the current time.

Submit an array of `{bytes, due}` with the client. A MIDI callback may return a reply with the same shape. All times are milliseconds on `performance.timeOrigin + performance.now()`. The router orders queued events by target time, then arrival order. It reads the current cables when each event is due. It does not delay a live message to wait for unknown future arrivals. A late submission keeps its original target and receives a nondecreasing dispatch stamp.

**JSON** downloads up to 512 trace rows, oldest first. The live view shows the most recent 64 in reverse order. A receiver reports receipt before the worker records a successful delivery. Cross-tab acknowledgements may arrive in a different order.

| Field | Meaning |
| --- | --- |
| `row`, `seq` | Worker order across control and MIDI rows, then MIDI dispatch number shared by all branches of one send |
| `due`, `stamp`, `sent` | Requested target, ordered target and actual worker dispatch time |
| `received`, `hidden`, `time` | Destination callback entry, destination visibility at receipt and worker log time |
| `from`, `to`, `bytes` | Directional IDs and the complete MIDI triplet |
| `via`, `gen`, `born` | Upstream generations, destination generation and newest generation eligible for this batch |

**Late** shows `received − due` in ms. Through and light replies keep the original target so this includes preceding hops. A pending or unpatched row has no receipt. Worker submission, receipt, sample generation and physical sound are separate observations.

The worker accepts batches up to 256 events within 30 seconds either side of its clock, queues up to 512 per output and caps unacknowledged sends at 128 per input. Full destinations drop their branch and leave others running. On page exit, loss of a message port or missing heartbeat, the worker retires the exact binding and discards its pending work. It pings every 2 seconds and expires a peer after more than 8 seconds without a response. These are service intervals while the browser is running. A different generation cannot inherit an old batch. Affected voices and lights clean up locally by generation. An independent direct path keeps sounding. Cutting a cable has no such cleanup. A 25 ms local gain fade releases each sounding voice.

## Reproduce

Use the Labs image with Node 22, Playwright and its installed Chromium, Python 3 and Xvfb. Leave the server running and run `make check` from this directory. The checks write screenshots, replay audio, timing samples and traces to ignored `build/`. Timing varies with the browser and host.

- `node tests/router.cjs` tests the real worker with invalid, late and stalled clients.
- `node tests/browser.cjs` exercises controls, captures local samples, checks a loopback proxy that strips the Labs prefix, verifies both index gestures and checks narrow layouts.
- `xvfb-run -a node tests/timing.cjs` runs headed Chromium through its local DevTools pipe with real tab visibility. Repeat with `--render` for a 48 kHz silent browser destination.

## Design sources

Jill's original miniMIDI virtual cable pairs in `src v0/miniMIDI.md` at `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5` and [the lab cable decisions](../patchbay/docs/adr/0002-separate-patching-from-processing.md) informed the editable return. GridPico at `2fa07061ca184bee3b4c56f3320a6d7efc78adb0` supplied the named binding, pending route, separate feedback and receiver evidence model. See its `connections/README.md`, `local-transport.js`, `local-routing.js`, `local-led-test.js` and `api/local-router.md` in the reference checkout and the [MIT notice](docs/GRIDPICO-LICENSE). This implementation uses a SharedWorker in place of GridPico's host and serial control path. It keeps disconnect cleanup in the receiving pages. The [Panic agreement](../orchestration/docs/adr/0002-stop-at-handoff.md) keeps output suspended through edits and reconnections.
