# R11 · MIDI room

Two browsers on one computer can play and edit the same session. Open the **Session** URL in one profile and the **Surface** URL in another. Each shows an APC Key 25, the last level accepted by the synth, the current cables and a delivery trace. The session also runs the sequencer and a silent triangle synth. All ports are simulated.

## Run locally

**Extracted miniMIDI-R11.zip** requires Node 22 or later. In the extracted directory run `node server.mjs`. No package install is needed. The archive includes the tested WebSocket module, fonts, licenses, a short self-test (`node unit.mjs`) and [timing evidence](results/timing.json).

**Labs checkout** uses Python 3, a C++17 compiler and Node 22. From the repository root run

```sh
make -C labs/virtual-rig/r11 run
```

The runner chooses a free loopback port and prints both links. Ctrl+C closes the room. One process holds one session in memory. Restarting it resets the room. The local runner uses a placeholder for the external Labs index at `/minimidi`. The hosted Virtual Rig stays unchanged.

1. Choose **Run 8 s** on Session. While the score runs, move the other surface's slider past 100. Both numbers and meters settle on 100. Turn K1 back a step for 99. Touch the fifth orange-row pad for 60. The revision identifies the last editor.
2. Choose **Hold chord** on both surfaces. Six voices share three green lights. **Unplug** one controller. The other three voices and lights survive. Edit the level and plug back in. The new surface receives the current level and starts with no held keys.
3. For single notes, click the lower four rows or focus the APC and press Q. **Record**, play the **R19 score**, finish and **Replay** to watch the silent waveform and lights. The roll uses R10's eight demo pitches. The trace also shows pitches outside those lanes.
4. Set **Delay per hop** and play **R10 phrase**. The first hop reaches Capture, the second reaches Voices and the third returns to Pads. **JSON** saves the last 512 rows. The live p95 pools all receipts in that window. The measurements below separate each destination.
5. Turn on **Play → Capture** and **Reflect MIDI output**. The cable guard counts second visits. The APC counts reflected output separately. **Panic** clears held notes and queued work across the room. **Resume** permits new traffic. Use Panic if you cut a cable between attack and release.

## What needs a server

The original R10 pages share a worker inside a single browser profile and need only static hosting. R11 uses a persistent WebSocket server to cross profiles or processes. The APC, sequencer, synthesis and Web MIDI binding run in clients. The server owns discovery, scheduling, cable revisions, acknowledgement checks, shared level and connection expiry. It carries no PCM. The session draws 512 local 48 kHz samples per active animation frame with up to 24 voices. Samples never go to an audio device.

The server binds only to `127.0.0.1`. Its asset list, exact Host, browser Origin, socket path `/minimidi/virtual-rig/r11/midi` and subprotocol `minimidi.r11` are fixed. The page denies MIDI, microphone and device permissions. There are no probe, storage, firmware or system control operations. Use a trusted local machine. This experiment provides no user authentication, TLS, clock synchronization across hosts or exposure to a LAN. A deployment beyond one computer would need those decisions and WebSocket upgrade handling. Static file hosting alone cannot run R11.

## Ports and ownership

- The [router](room.mjs) uses R10's Keys → Capture, Play → Voices and Lights → Pads. It also permits Keys → Voices. Acknowledging a note can create one matching through note or pad return. The server owns sequence numbers, ancestry and connection generations. A second visit to a musical peer stops the branch. Pads are terminal. Repeated notes with independent origins remain valid.
- Panel → Gain is a fixed musical control path. CC7 on channel 1 is absolute. CC48 is relative by one to three steps. The synth applies each edit in order, limits it to 0–100 and replies with channel 16 CC7. Only a matching receipt from the live synth advances the revision. For example `B0 07 7E` requests 126 and both surfaces receive `BF 07 64` for 100. The orange pad row is an eight-step meter. Channel 7 note-on writes below note 40 are reserved for LEDs, including `96 00 15` for green pad zero. Both return formats are rejected on input.
- [bindWebMIDI](web/midi.mjs) accepts a supplied MIDIAccess, explicit keybed, panel and output IDs, and input, attach, detach and error callbacks. It opens only that trio, handles state changes, retires old handlers and sends feedback through MIDIOutput. This runner supplies in-memory EventTarget ports linked to the R09 element. There is no device permission request. The test covers this interface and synthetic MIDI timestamps. Physical devices, OS drivers and browser permission prompts remain untested.
- The [socket client](web/client.mjs) joins one role per connection. A room accepts four controllers, one sequencer and one synth. A duplicate session URL joins as another surface. The server pings every 2 s and retires a peer after more than 8 s without a reply. Closing, unplugging or expiring a source removes queued work, voices and lights with that generation. Reconnects receive fresh IDs, wiring and the last confirmed level. Prior batches are never replayed to replacements. A gain already handed to a live synth may complete after the editor leaves.
- Times use `performance.timeOrigin + performance.now()` in milliseconds on the same host. Web MIDI events use the input event timestamp plus that origin. The queue orders targets by due time and insertion order. Equal-time chords keep their order. Original targets survive all hops. Reducing the delay preserves the destination's previous delivery order. Limits are 256 events per batch, ±30 s scheduling, 512 pending inputs per source and 128 unacknowledged deliveries per destination. Full queues reject batches or report a full sink. Panic remains available. The router is for musical events, with no sample clock guarantees.

## Delivery comparison

On 20 December 2026 two isolated Chromium 134.0.6998.35 processes returned **648 of 648** R11 receipts in order. The fresh R10 control delivered **162 of 162** in one context across three tabs. Each new row used three repetitions of the same 18 MIDI messages with 50 ms lead time. We checked all bytes, target offsets and receiver order, including simultaneous chords and both copies of each light. R10's retained replay supplied the reference note and light bytes.

Each cell gives **p95 lateness / p95 absolute interval error in milliseconds**. Lateness is receiver callback entry minus the original target. Interval error is the absolute difference of successive latenesses within one phrase and destination. Nearest-rank p95 uses 54 deliveries and 51 gaps per port for fresh runs. The retained R10 rows pool 162 deliveries and 153 gaps per port across foreground choices.

| Trial | Capture | Voices | Origin pads | Session pads |
| --- | ---: | ---: | ---: | ---: |
| Retained R10, silent | 2.2 / 0.9 | 3.6 / 1.7 | 4.1 / 1.7 | — |
| Retained R10, digital rendering | 2.2 / 1.0 | 3.5 / 1.5 | 4.1 / 1.7 | — |
| Fresh R10, SharedWorker | 2.4 / 1.5 | 3.6 / 2.1 | 4.3 / 2.1 | — |
| R11, no added delay | 2.7 / 1.3 | 5.7 / 2.9 | 7.2 / 3.3 | 6.0 / 2.8 |
| R11, 12 ms per hop | 15.1 / 1.4 | 29.5 / 2.6 | 44.9 / 2.9 | 43.0 / 2.9 |
| R11, 35 ms per hop | 39.4 / 2.1 | 76.7 / 3.0 | 114.2 / 3.4 | 115.0 / 3.8 |

In this clean run the WebSocket path added 2.1 ms to p95 synth lateness and 2.9 ms to the return to the originating pads compared with the fresh R10 control. The corresponding p95 interval errors rose by 0.8 and 1.2 ms. With 35 ms added on each delivery, a light needs at least 105 ms to return. Keep immediate gesture feedback local and use the synth reply to show the committed value. Prefer R10 for one profile and R11 when separate clients need to share state. Load and rendering differ. These short headless trials measure callback timing on one host. They establish no background-tab, Wi-Fi, acoustic, RP2040 or RP2350 timing guarantees.

## Repeat the checks

```sh
make -C labs/virtual-rig/r11 check
make -C labs/virtual-rig/r11 bundle
```

The [input manifest](pins.json) verifies 22 local files before building, including R10 d9d3690, R09 eb2dd74, R19 af7300e and fonts aa06e7e. The score generator reads only the R19 eight-packet C++ fixture and treats each SOF offset as 1 ms. The R09 gestures are simulator expectations. No device or ongoing lab work is needed.

The Labs image has Playwright 1.51.0 with Chromium and its WebSocket implementation. The source server can also use the `ws` dependency in package.json. The offline ZIP build verifies the pinned Playwright Core utility module and includes its notices. It smoke-tests the extracted server without global modules. The tests use isolated loopback ports. Browser playback and device APIs are blocked. Test outputs in `labs/virtual-rig/build/r11/` include timing.json, session.png, remote.png, session-playing.png, surface-playing.png and phone.png. The committed [run](results/timing.json) stays separate from new measurements.

[Unit checks](unit.mjs) cover invalid messages, capacity, stale replies and bindings, control races, equal notes, delay changes, MIDI gestures and digital sample gain. Browser checks in the checkout (`browser.cjs`) exercise real sockets and the virtual controls, R19 record and replay, held-chord ownership, automatic and manual reconnects, a missed heartbeat, a duplicate session, removal with 80 ms queued delay, loop suppression, panic, six widths and both Labs links. A controller that stopped answering heartbeats expired in 9,999.33 ms during the recorded run. Its replacement recovered the confirmed level without reviving any notes.
