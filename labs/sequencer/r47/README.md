# R47 · NIGHT 8

[Open NIGHT 8](https://ai.dweomyr.it/minimidi/sequencer/night8.html) · [Timed replay](fixtures/replay.json) · [Studio readback](fixtures/settings.jsonl)

**Give the band a beat of silence or let your hand start the song.** Reed, Halo and Pocket play the R46 score. Track 4 is yours. The page starts silent. Press **Sound off** to enable a local preview using the original samples.

| Try | What happens |
|---|---|
| Record → Play → wait → hold **A** | The rest stays in the take. The test waits 240 ms. |
| Reset → First note → Record → hold **A** | D–F–A lands together on beat one. The first D plays once. |
| Leave **Hear** on for PC and switch off its **Record** route before arming | PC chords stay audible without starting the take. Choose APC keys under **Play from** to start it. |
| Queue break | Halo drops out on the next bar. The rest of the band plays on. |
| Finish 8 bars → Keep 8 → +10 ms → Undo move → Save take | Skip the wait, move one event in a spare copy and export the take. Keep works even if you forgot to arm. |

**Clock test** · Set Follow to PC, keep Play from on PC and feed 100 BPM. The tempo locks while stopped. Enable Remote for PC to try Start, Stop and Continue. Settings save and recall are explicit and browser-local. The inputs are simulated.

## What passed

The pinned R46 NIGHT 8 pack is from `labs/mmedia` at `a26b3941703abfce9aa8b159f024fb93729b49cc`. The pack verifier checked 18 files, including the 6,819-byte SQC1 score. The project loads stopped and unarmed at 125 BPM with internal clock, clock output and remote control off.

- **Playback** · All 350 MIDI deliveries and the opening tempo match. The first chord follows Program Change at frame 11,520. Native and WASM give identical replies across 1,295 commands, including playback in 1, 32, 48, 64, 127 and 4,096-frame blocks and one full window.
- **Sound** · The offline R46 sampler with Ember renders 737,280 stereo frames in 64-frame blocks. Both PCM16LE channels match the R46 reference SHA-256 `104d387fbc025ba55ab19858d317c6deb0e2fc9a0259c2eaac3f149ce7d84625`. No steals, starvation, missing samples, clips, drops or active tails at the end. The interactive page uses a lighter Web Audio preview. Use `build/r47/night8.wav` for the exact print.
- **Recording** · Play starts at frame 480 and the chord arrives at 12,000. First note waits until 12,000. The same D from another source arrives quietly on that frame and releases 17 frames later. Four attacks recorded, three monitored. Releases, a zero-velocity attack, CC, pedal, PC, clock, the panel and a monitor-only source cannot trigger the arm. Manual Play also works in First note mode. During playback Record starts or ends a pass immediately.
- **Clock** · Output sends 768 pulses at 24 PPQN to the selected ports during play. Only the chosen remote can Start, park with Stop, Continue or set song position in sixteenths. Local Stop rewinds and disarms. Panic disarms and latches until resumed. A tempo cue cannot displace an acquired follower.
- **Dropout** · With pulses missing from frame 359,040 the band freewheels. Halo switches exactly once at 368,640, the start of bar 5. Pulses resume at 373,440. Six good intervals restore lock, the tempo eases to 100 BPM and only **This is one** moves the bar line.
- **Keep 8** · Capture the last eight complete bars at the recording input. An optional band tap also captures the score, independently of overdub. Band alone uses 351 of 512 rows. With that window full of music, another 161 moves fit before the next downbeat. Move 162 overwrites the oldest row. Incomplete history, overflow and a marked gap leave the last good copy intact. The kept take includes its opening held keys, pedal, programs, settings, start frame and nine boundaries. With Record untouched, a request in bar 10 recovers bars 2–9. A key and pedal cross the opening cut, release 17 and 54 frames later, and a fresh attack in bar 10 stays out. The band test moves D3 from frame 11,520 to 12,000, then undoes the edit.

## Replay for APC and Studio

From `labs/sequencer` in a checkout containing the pinned Git object, use Node, C++17, Emscripten, Arm GNU and Python with Playwright Chromium. Lua 5.4.8 comes from the in-tree archive. No network, audio device, card or board is needed.

```sh
make r47
make r47-sanitize test r24-trace jump-trace
node r47/replay.mjs firstNote | build/r47/run >build/r47/first-note.jsonl
```

`make r47` reconstructs and verifies the pack, checks the committed fixtures, cross-builds the owner, runs the page in an offline browser with an in-memory audio sink and installs the tested files in `dist/`. To check an existing pack first, run `node r47/prepare.mjs '/path/to/NIGHT 8'`. Open `build/r47/NIGHT-8.html` directly or use `make serve` on a free lab port 8110. The regular desk links to NIGHT 8.

[replay.mjs](replay.mjs) accepts `play`, `firstNote`, `keepEight`, `rolling`, `remote` or `clock` and an optional replay JSON path. It expands absolute times into the [line adapter](driver.cpp). [check.mjs](check.mjs) checks each command stream and its applied results.

| Field | Convention |
|---|---|
| Time | 48,000 frames/s. 2,880,000 ticks/quarter. At 125 BPM, 125 ticks/frame, 92,160 frames/bar and eight bars in [0, 737280). Tempo values in milli-BPM. |
| Run | Start fresh. Advance [previous frame, action frame), then apply actions at that frame in file order. Observe each reply immediately. The next advance services that frame's score. |
| `boot 0` / `boot 1` | Recording input alone / include the score tap in Keep 8. Track 3, slot 0 is the fourth lane. Track −3 means no armed target, recorder −1 means idle. |
| `settings 1 -1 -1 0 5 3` | First note (0 for Play), follow off, remote off, clock output mask 0, monitor mask 5, recording mask 3. Bits 0, 1, 2 represent PC, APC keys and Aux. Bit 3 is the excluded panel. |
| `midi 0 144 50 74` | Source 0 plays D3 at velocity 74. MIDI status and bytes are decimal. `score` and `monitor` rows use [frame, track, status, a, b, source, port]. Playback is port 0 and direct monitoring is 4. |
| `recorded` / `kept` | Pattern [tick, status, a, b, source, pass]. Take [id, relative frame, original score tick, track, status, a, b, source, port, kind, value]. Kind −1 is MIDI and 0 is tempo. Edit and replay by relative frame, then ID. |
| Opening | `startFrame` is absolute. `barFrames` are offsets. Held keys use [absolute frame, status, a, b, source, track, port]. Pedal is a channel mask per source. Program is PC + 1 per channel with zero for unknown. |
| `clock` | Pulse trains are compressed. Checkpoints give [frame, tick, clock, milli-BPM, Halo slot, pending slot]. Clock 0 internal, 1 following, 2 freewheel. Launch rows give [frame, request ID, status]. |
| Status | Applied 0, queued 1, cancelled 2, invalid 3, full 4, empty 5, busy 6, too short 7, history lost 8. |

## One firmware

[Performance](../include/mini/performance.hpp) wraps one loaded, idle C++ Sequencer. One owner applies commands between service windows and exposes `read()`. Route the optional `Sink.pulse` callback to the selected output mask. Rebuild consumers with the appended callback. The [fixture loader](night.hpp) supplies this score, routes and scene. The text driver, browser and console harness stay on the host.

[console.cpp](console.cpp) exercises a proposed binding in real Lua with simulated serial fragments. `return mm.seq.recordStart('firstNote')`, `return mm.seq.recordStart('play')` and the no-argument getter return status, applied mode and revision. A partial line dies on disconnect. The panel works independently. Reconnect reads the panel change. A busy write during recording leaves the previous setting and revision intact. Retry after Stop and explicitly Save to recall the setting unarmed.

[Arm build](arm.sh) · `-Os`, Cortex-M33 softfp and Cortex-M0+, relocatable objects. Both use 139,140 B BSS and 4 B initialized data. The player uses 77,616 B, cues 10,272 B and the performance owner 51,240 B including history and spare. Text including read-only score occupies 35,488 B on M33 and 36,768 B on M0+. No external memory, SD or allocator is required by these objects. Size excludes the rest of firmware, stack and audio buffers.

**R61** can compare input order, target and actual applied state against the two fixtures. **R63** still needs integrated timing with the panel, physical serial, storage and audio on the assigned rig. R47 measured software only.
