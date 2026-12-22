# R160 · Record the band, free the rack

**R164** — copy the staged `runtime/` as a unit. Add it with CMake and link `mm160`, or compile `runtime/src/*.cpp` separately with C++17 and `-Iruntime`. Use one Sequencer profile throughout the player. `rack/` contains the pinned R159 dependency for the example only. Link R159 once. The tape and clock need neither a rack nor a UI.

**Listen offline** — `reference/relay.wav` in the handoff is 10 seconds of stereo PCM16 at 48 kHz. Nothing starts playback. [The example](example.cpp) records a 120 BPM bar with slightly late alternate keys. The rack has four voices and only two program pages. It first refuses Cascade, then loads it after both old programs are gone.

| Seconds | What plays | CRC32 of 96,000 stereo frames |
|---|---|---|
| 0–2 | Tines on 1, sequenced Kit on 10 | 03c13e3f |
| 2–4 | Tape alone, score cleared, rack empty | 03c13e3f |
| 4–6 | Tape plus Cascade on 2, VM voice and two inserts | 667e7f02 |
| 6–8 | Overdub alone after unloading Cascade | 667e7f02 |
| 8–10 | Restart and undo to original tape | 03c13e3f |

## One owner, one frame clock

`mini::Sequencer` starts idle. Feed the chosen internal cable to `song.input(mini::Input::Record,m)` while `song.overdub(track)` is active. End with `song.endTake()`. Monitoring is a separate explicit route. Keep status type, release velocity, data bytes and order. Clear the channel nibble and source at the routing boundary. Select the destination by track. In the example the melody and drums are independent. Route System to `Input::Clock` for MIDI Start, Continue, Stop and 24 PPQN pulses.

Use half-open windows and 64-bit absolute 48 kHz frames. `song.advance(n)` emits timestamps in order. Render to each timestamp before dispatch, then fill to `song.transport().frame`. Use 1–480 frames in this example. The exact [42 rack deliveries](evidence/trace.csv) are frame, cable, status, a, b. The [28 after reload](evidence/restart.csv) match the first pass with a 192,000-frame offset. A fresh player starts at zero. Apply a host epoch if replacing a player mid-session.

### Applied page follow

```cpp
auto h = mm160::position(song, track); // mm160.hpp, zero-based
auto first = h.window(visibleSteps, manualFirst);
if (h.playing) display(first, h.step - first, h.beat);
```

Read after applying actions and before input or paint. `tick` is the track phase in musical ticks, `step` the displayed sixteenth, `beat` its four-row bank. `frame` never rewinds on a seek. `slot` and `pending` are separate. A pending launch stays pending until dispatched. `window` follows running tracks, leaves a fully visible pattern at zero and respects stopped browsing. No action is sent to the transport. Keep the edit target captured on press through release.

For R157 include `follow.hpp` and call `mm160::publishHeads(song, set)` before input and paint. This optional projection maps tracks 0–7 to the eight columns. It refuses incompatible active heads or pending slots outside the five-slot, 32-step layout without partially updating the surface. It leaves local navigation and arm, instrument and mix choices with their owners. Use `panel.visibleBeat()`. [Real R157 feedback test](follow.cpp) and [one-based results](evidence/follow.txt) cover 4 → 5, 8 → 9, 32 → 1, 24 → 3, held edits, fixed Detail and stopped browsing. Native and WASM agree.

## Stream and recover

```cpp
mm160::Tape<2> tape(store); // persistent caller-owned workspace
// At the downbeat, supply a reserved, fresh object ID.
auto rc = tape.record(1, 96000);
if (rc != mm160::Status::ok) report(mm160::reason(rc));
// Once per frame during playback or recording
auto out = tape.tick({left, right});
// Between renders, on the same serialized owner
rc = tape.service(4);
if (rc != mm160::Status::ok) report(mm160::reason(rc));
// At cursor zero after commit, tape.overdub(2) prints one new lap.
```

- `tick` performs no I/O. It monitors the dry input and adds the old loop once, with saturation counted per channel. Optional overdub feedback is 0–10,000 basis points. Use zeros for tape alone. The head wraps at exactly the requested frame count, including partial last pages. No automatic splice or time stretching. Match the endpoints in the source. This performance has zero wrap delta in both channels, zero clips and peaks 2,272 and 3,693.
- Start at the applied boundary and tick with the audio clock. Skip ticks to hold tape phase on pause. MIDI synchronization controls the score. Fixed-rate tape keeps its recorded duration across tempo changes and score jumps. The host chooses whether to restart tape. Stop tape separately for a rewind or Panic, and silence the rack on Panic. A stopped tape passes dry audio.
- `Store` transfers complete 2,048-byte pages by ID and page number. Supply per-take quota, exact read/write callbacks, and sync returning true only for a complete durable candidate. `service(budget)` runs at most that many synchronous operations. Keep blocking device I/O away from the render callback. Use a staged backend if necessary. After `play()` prime reads with `service` before ticking. During recording service regularly and drain through `!pending()`. The first 480 frames are cached over the wrap. `take()` changes only after sync. A full or starved queue, lost page or failed write/sync stops tape and reports `fault()`. Discard unsynced objects. Reopen with `play()` and prime. `stop()` aborts an unfinished take. `undo()` while stopped validates and selects the previous take. One parent is retained.
- [File test](files.cpp) uses one page in each direction and a disposable third object. It handles missing media, streams back a marker overdub and undoes it. [Controls test](check.cpp) covers a 1,441-frame loop, half feedback, stalled service, CRC failure, refusal, recovery, MIDI capture and edit, clock loss and return.

## Project sections for R161 and R164

Add the following named bytes from `reference/sections/` to the common project. `ref.bin` is a fixed test container for replay comparison only. R164 owns the assembled project and slot assignments.

| Name | Bytes | Contents |
|---|---:|---|
| song.bin | 2,427 | Studio SQP1 with 20 rows and one recorded pass |
| tape.bin | 24 | T160 magic, rate, length in frames, current ID, parent ID, CRC32 of preceding bytes |
| take1.r15 | 409,600 | Original 200 pages |
| take2.r15 | 409,600 | Overdub 200 pages |

Use `score.hpp` with `studio::saveScore` and `studio::loadScore` on a fresh idle Sequencer. Pass exact sequential callbacks and check section bounds and integrity in the enclosing project. Keep the previous player until the replacement validates. SQP1 stores musical definitions. Project-level instrument assignments and routes stay separate. Avoid playing a printed score twice.

For tape use `project.read(name,page*2048,dst,2048)`. Each R15-derived little-endian page has magic, zero-based page, take ID, 480 signed stereo LR frames starting at byte 12, length at 1932, zero padding and CRC32 at 2044. `restore(manifest)` checks both files while stopped before accepting them. No automatic playback. Use new IDs for writes outside the immutable project. Publish a new manifest and referenced files together after commit.

## Verification and limits

[Results](evidence/check.txt) · [Clock and window trace](evidence/controls.csv) · [R157 test](follow.cpp)

Run `bash smoke.sh` in the staged folder with GCC 12+ and Python 3. `bash smoke.sh sanitize` runs ASan and UBSan. `bash smoke.sh all` adds Emscripten, Node, Arm GCC and Python Unicorn 2.1.4. `node wasm.cjs reference` checks the included standalone WASM against the native project and PCM. A CMake Release build also matched. Rebuild the stage from the lab with `python3 r160/prepare.py`, run the two extended checks in `build/r160`, then run `bash r160/export.sh /absolute/fresh/path` from the lab after committing.

| Environment | Player bytes | Verification |
|---|---:|---|
| Desktop | 29,424 | Native render and fresh process restart |
| WASM | 29,384 | Exact project and PCM at block sizes 1, 48, 127, 256 and 480 |
| Emulated M0+ code on M0 | 29,384 | 44,972 flash bytes, 1,124 stack watermark |
| Emulated M33 | 29,384 | 39,772 flash bytes, 1,096 stack watermark |

The embedded test map reserves 40 KiB internal RAM including 8 KiB for stack. The 2,360,069 bytes of simulated media and observation arrays are separate. The deck needs no full-loop array. Host `Tape<1>` uses 6,112 bytes, `Tape<2>` 10,208. Each added read/write pair costs 4,096 bytes. One pass needs 204,800 bytes/s per direction. No physical driver, sustained throughput, target latency or polyphony measurement. No device images. The shared player and all nine builds must carry the position projection into their own views.

The small Sequencer profile retains 8 × 8 patterns with 128 rows, 16 passes, 64 history events, 32 scheduled tails, 32 tracked voices and 12 pending requests. Check return statuses and overflow counters. The full lab build is unchanged. The assembly uses the Sequencer at 2135009f55b1, the R141 parent and candidate approach at 1904ff0064c8, R15 page arithmetic at 696b6bee73f3, R159 rack 02345b589855 and R157 surface 1cb16dff6f65. Shared baseline `docs/one-minimidi.md` at 8cd052828816. This component supplies sequencing and tape evidence for checks 3–6. Sample streaming and full project integration remain with R161 and R164.
