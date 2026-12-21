# Two bars clear · R106

**Play D–F–A–C. Take your hands away. Pull the drums and bass out for four seconds. Bring them back and hold the whole D minor seventh over your loop.**

[Open the rehearsal](https://ai.dweomyr.it/minimidi/sequencer/rehearsal.html) and press **Play**. The chart follows the actual render. For a quick comparison choose **Kit + Bass**, cue **Break** and then **Return**. Choose **Panic test** to interrupt the held chord. The sound toggle is shared with the other demos. **WAV** exports the selected mix. The timing panel also carries all seven CSVs.

[Portable score](rehearsal.hpp) · [One-clock example](portable.cpp) · [Gestures](fixtures/score.csv) · [Recorded clip](fixtures/clip.csv) · [Deliveries](fixtures/deliveries.csv) · [Audio by bar](fixtures/bars.csv)

## Player card

Use a fresh APC Live set with its factory rhythm, Pad and routing. Work in RAM. The fixture reserves empty Reed **E** and sets **120 BPM**. Keep the default Clip Stop track buttons. Shift alone opens the page picker. Count grid rows from the top and columns from the left.

| Bars | Time | Play |
|---|---|---|
| 1–2 | 0–4 s | Tap Shift, top pad 7 for Voice, then top pad 3 for Reed. Press Play then Record. Play D4 on beat 1 and F4 one sixteenth after beat 2. In bar 2 play A4 on beat 1 and C5 one sixteenth before beat 3. Tap Record again on beat 4. |
| 3–4 | 4–8 s | Leave the keys alone for one full repeat. Turn encoder 1 left, then sweep right. On beat 3 of bar 4 tap **Kit**, then **Bass** on the track row. Both Clip Stop lights queue a change. |
| 5–6 | 8–12 s | Reed and Pad carry the break. On beat 3 of bar 6 tap the same two dark buttons again. |
| 7–8 | 12–16 s | The downbeat returns. One sixteenth before bar 8, hold D4 F4 A4 C5 together. Pedal down just after the downbeat, lift the keys, let the clip play C5 over its live twin. Pedal up before the end. Stop on the next downbeat. |

**Preparing E by hand on stock Live.** Skip these steps when using `prepare`. Use a fresh RAM set only. The setup briefly starts the band, so keep the destination muted. Tapping Shift between pages opens the picker.

1. Choose Macros (row 2, pad 2), then bottom pad 6 for 120 BPM. Choose Scenes (top pad 4), then bottom pad 3 for empty Reed E.
2. Choose 32 steps (row 2, pad 4). Tap bottom pad 8 once to put a temporary note at step 32. Live needs one populated cell to launch the slot.
3. Choose Scenes again. Tap bottom pad 3 to launch E, then Stop. Reopen 32 steps, tap bottom pad 8 to remove the note and wait a second. E stays selected. Begin the card above.

The controller-only test taps panel notes `98 25 5 · 98 35 2 · 98 27 7 · 98 35 2 81 · 98 27 7`. After discarding the setup downbeat and waiting for its releases, the test matches the direct setup’s clip, sink messages, state snapshots and every PCM sample. Human timing and real keys remain unmeasured.

## What to check

At 48 kHz one frame includes both channels. A sixteenth is 6,000 frames. A two-bar clip is 192,000. Window ends are exclusive. All timestamps in the files are relative to the first Play. There is one clock, Live’s existing transport.

| Pitch | Played frame | Velocity | Cell, counting from 1 | First repeat frame |
|---|---:|---:|---:|---:|
| D4 | 48 | 32 | 1 | 192,000 |
| F4 | 30,048 | 64 | 6 | 222,000 |
| A4 | 96,048 | 96 | 17 | 288,000 |
| C5 | 138,048 | 127 | 24 | 330,000 |

Live stores one key and velocity per melodic cell. The rolled chord records just behind the grid. The four recorded notes play once each during bars 3–4, then repeat through the break and return. Live key lengths are 6,000 frames. The clip’s 83% gate lasts 4,980 frames. The separate simultaneous chord plays with Record off. No automatic chord expansion. Encoder 1 changes Tone from 74 to 32 and then to 116.

- **Break at 384,000.** Kit and Bass stop together. Their isolated stereo mix has no nonzero frame in [384000, 576000). Reed and Pad attack on the boundary. The last nonzero rhythm frame before the break is 373,273.
- **Return at 576,000.** Kit 60 and 62, Bass 38, Reed 62 and Pad 50 arrive in that order. The rhythm stem resumes at that frame. Existing delay returns keep sounding across both edges. Two separate probes mute all new strip inputs at the respective boundary. The last nonzero returns are 433,705 and 625,705, both 49,705 frames past the change.
- **Two owners.** The focused live Reed uses source 14, the sequenced one uses 6. Both hold A4 at 672,000. Its clip release at 676,980 leaves all four live notes intact. At 684,048 only the pedal holds those four. The C5 clip release at 718,980 leaves them intact again. Pedal up at 756,000 retires the chord.
- **Stop at 768,000.** Process Stop before the next block. The stock Panel calls `Music::quiet`, clearing the mixer and delay. The last full-band nonzero frame is 767,999. All 24,000 subsequent frames are zero.
- **Independent Panic at 672,096.** Start a fresh take and replace score rows starting at sequence 41 with [panic.csv](fixtures/panic.csv). Queue an old Play, then Shift + Stop during the chord. The R97 latch cuts before rendering. Subsequent Record, pad and key packets cannot reopen it. The next 119,904 frames are zero. A fresh Play after this observation starts sound in the memory sink, then the test latches Panic again. This tests the digital path only.

**Panic detail for APC and Virtual Rig.** Both pinned players call `seq.stop()` in their emergency rewind path. Three already scheduled note-offs still reach the internal patch at 676,980 (Bass and Reed) and 716,400 (Pad). No new attacks, held gates or nonzero output samples survive. A check requiring an empty internal release queue would fail on these pins. Keep that distinction when comparing a future implementation of `seq.panic()`.

## Why start one millisecond late?

The first note goes straight to the live voice. The same press also edits a step that the sequencer may still have time to play. The separate D4 test starts from an empty slot each time. It keeps both attacks whenever Live emits them.

| First key frame | Recorded cell | Clip attack during recording | First repeat |
|---:|---:|---:|---:|
| 0 | 1 | 0, after the live attack at the same frame | 192,000 |
| 48 | 1 | None | 192,000 |
| 2,976 | 1 | None | 192,000 |
| 3,024 | 2 | 6,000 | 198,000 |

At 62 ms and 63 ms the two inputs fall on opposite sides of the 62.5 ms midpoint. Rounding them to a 192-frame window would hide this. Native and WASM R101 and R105 agree. Run `build/r106/r105/run grid` after building to see the key frame, actual attack frame and source. The main score leaves the deliberate 48-frame offset intact.

## Replay on the same player

Vendor only [rehearsal.hpp](rehearsal.hpp). The C++17 score is 48 ordered eight-byte gestures and a four-byte cursor. [portable.cpp](portable.cpp) shows a complete synchronous consumer of the C++20 Live player. The existing firmware’s `SHOW` has a different arrangement. Keep its automatic cursor off during this replay.

1. Explicitly initialize a fresh stopped player with its embedded bank. Call `r106::prepare(player.p)` once. Abort on refusal, including a nonempty E, Panic or running transport. Never apply this to an edited user set.
2. Allocate a Replay session with `host.replay()`. Install the player’s ingress observer. For each block including frame 768,000, dispatch the score **before** draining and rendering once. Abort on late or refused dispatch, session loss, Stop from the operator or a changed Panic epoch. Discard the cursor. A script must never reset a latch.
3. The sender receives `{frame,cable,status,a,b}`. Sequence is the zero-based array index. `host.receive` takes a USB MIDI packet with first byte `(cable << 4) | (status >> 4)`. Supply receipt microseconds separately. Keys and sustain use cable 0, panel controls cable 1. The event goes through R96 Replay, R97 tickets, `Player::dispatch`, `Panel::event` and the normal mixer. No second USB producer should write the FIFO.
4. Use 48-frame blocks. Retain the actual within-block MIDI offsets. For a diagnostic width of 64, split the block at `cursor.nextFrame()` and resume to the original boundary. Audio and event frames matched the 48-frame pass exactly.

## Digital references

[Per-bar checks](fixtures/bars.csv) · [Isolated edges](fixtures/edges.csv) · [Lights and owners](fixtures/states.csv)

| Source | Stereo CRC32 | Peak | R97 mono CRC32 | Peak | Sample starts | Steals |
|---|---|---:|---|---:|---:|---:|
| Embedded flash | `8be76c78` | 14,336 | `42bae1a3` | 14,257 | 74 | 0 |
| Synth fallback | `063bf71b` | 14,001 | `cf8c37b8` | 13,510 | 0 | 0 |
| Full R98 bank in memory | `c2e5dfb0` | 15,071 | `90fa9a81` | 14,658 | 74 | 1 |

The full bank steals one of four attack slots at frame 672,000. All four held synth bodies survive. Both players produced 204 ordered sink deliveries, no late or dropped score events and no rails. The mono fold uses R97 at ceiling 32,767. CRC32/ISO-HDLC covers little-endian PCM16 samples in [0, 768000), interleaved L/R for stereo. In the edge file −1 means no nonzero sample. A key event and its first sample can differ. The first Reed event is at 48 and its isolated sound begins at 50.

- `score.csv` contains the simulated input, ordered by frame then sequence. The first Replay session in this fixture is 25. Bind the real session locally. `clip.csv` lists populated zero-based steps. The other 28 are empty.
- `deliveries.csv` contains every post-patch sink message, including CC64 fan-out. For simultaneous events use strip order, then existing order within that strip. The script orders Play before Record and input before scheduled events.
- `states.csv` samples after the 48-frame block beginning at the listed frame. Enabled and pending are strip bitmasks, down and held are source bitmasks of melodic voices. Keys encodes live D/F/A/C in bits 3 to 0. Pedal refers to direct Reed. Kit and Bass lamp states use 0 dark, 1 playing, 2 queued. The CRC covers the 55 four-byte `panelPacket` values in index order. No physical lamp delivery is implied.

## Reproduce offline

From `labs/sequencer` with local Git objects for APC Live `3e51dc1857a7` (R101), `64061fdd9210` (R105) and mMedia `afd6c8664313` (R98). [pin.sh](pin.sh) extracts the player, Patchbay, Lua role generator and public synthetic bank to ignored build directories. Sequencer uses the unchanged core from `7abeff13487f`. No checkout switching or network needed.

```sh
make r106
make r106-sanitize
```

Use GCC C++20, Node 22, Emscripten, Python 3, Playwright Chromium and Arm GNU. `make r106-trace` runs just the engine comparisons and portable smoke test. The complete task also verifies eight downloaded WAVs and all CSVs with networking and sound output disabled, and installs the self-contained `build/r106/Two-bars-clear.html` at `dist/rehearsal.html`. Use `make serve` on port 8110 if the host is not already running. `check.cjs` derives the full expected delivery list separately and compares native, WASM and checked-in fixtures. For deliberate fixture changes only, `node r106/check.cjs --update` regenerates the CSVs after checks. No recordings are stored in Git.

**Where to watch the deadline.** Two native host runs each timed five passes of 16,001 digital blocks including Stop. The slowest blocks took 11.000 and 56.268 µs, with zero over 1 ms. The highest median across corresponding blocks was at frame 672,000 in both runs (6.560 and 6.620 µs). That is the first bar-eight downbeat with the live chord still held. The test times Replay ingress, dispatch, rendering and the mono fold with a steady clock. Host scheduling varies. Use the frame to place a board measurement, never to estimate Alpha’s margin.

The Arm relocatable links include the digital example, player, fixed bank and engine. Cortex-M33 text/data/BSS are 65,568 / 4 / 183,728 bytes and M0+ 68,574 / 4 / 183,728 with Arm GCC `-Os` soft-float. These are object totals before runtime, stack, final linker placement and board services. No PSRAM needed by the score. [render.cpp](render.cpp) uses large desktop-only observation buffers. Physical audio, DMA, USB latency, SD access and the 1 ms Alpha deadline remain unmeasured for this score. No bench access or saved-set writes.
