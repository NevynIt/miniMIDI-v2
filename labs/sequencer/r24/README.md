# R24 · Afterimage

**It’s beat two of bar 10. Keep bars 2–9.** The player recovers 60 deliveries over 18.4 seconds from a running performance. Three keys were already down. C4 is still held at the cut.

| Getting to A4 at bar 9 | Instrument / FX | Route | Pan | D3 keys held |
|---|---|---|---|---|
| Replay from the saved bar-2 project | Glass / Echo | B | 80% right | 0 |
| Jump live from bar 2 to 9 | Felt / Room | A | Centre | 2 |

In the live run, `seek(8 * bar)` skips both D3 releases, the program switch, the route edit and the fade. A4 arrives immediately. The bell still delivers its committed release and echo. No state was chased or reset. This comparison uses memory receivers throughout.

## Try it

Run from `labs/sequencer` on branch `labs/sequencer`. Open `build/r24/Afterimage.html` directly after the build. Choose **Enable sound**, then **Play take** or **Play jump**. The editor also works with audio disabled.

```sh
make r24                        # C++17, em++, Node, Python, local Playwright + Chromium
make r24-trace                  # native and WASM without the browser
make r24-arm                    # arm-none-eabi-g++, objects only
make r24-sanitize test sanitize r04-trace jump-trace parity score-test
```

1. Set the APC’s **CC1 value** to 0 and apply. Pan moves to hard left. Choose event 24 to see the score take over.
2. Select **Overload** and recover. Fourteen needed rows are gone. Your edit survives. Try **Too soon** and **Missing bar**.
3. Save, reopen or undo. A note attack and its release are independent editable messages. Changing just one can leave a key held. The original live jump stays independent of edits.

## Files for R25

**afterimage-1** is the pair [start.json](fixtures/start.json) + [take.csv](fixtures/take.csv). [trace.csv](fixtures/trace.csv) shows expected post-delivery states for replay and jump. The browser packages the pair as `{project,take}`, with CSV text in `take`. To reopen the checked-in pair in a fresh native process after `make r24-trace` run

```sh
node -e 'const f=require("./r24/files.js"); console.log(f.restore(require("./r24/fixtures/start.json"),require("fs").readFileSync("r24/fixtures/take.csv","utf8")))' |
  build/r24/run | python3 -c 'import json,sys; s=json.load(sys.stdin); print(len(s["rows"]),s["states"][-1]["held"])'
# 60 [[960023, 144, 60, 88, 1, 0, 4]]
```

**Time** · Absolute frame 96,000 is the first included frame. 979,200 is excluded. Request frame 1,008,000 includes part of bar 10 in history only. Use `(frame,id)` in the take for literal delivery, relative to 96,000. For a window `[a,b)` subtract `a`. The project includes all nine relative bar boundaries, including the end. Reference clock 48,000 Hz, 2,880,000 ticks per quarter, 4/4. The tempo drops from 120 to 100 BPM at relative frame 192,000. `scoreTick` is provenance in the original score, authored for cues and reached for MIDI. Frame edits keep this provenance. Changing a recorded tempo message leaves the other absolute deliveries in place.

**State** · Load the saved controls, prepared token map, connections and held keys before the first row. Key onset `onFrame` is absolute. Keep source, channel, key, velocity, track and port. `held` is the main tap. `guestA` and `guestB` describe mirrors of track 0. Avoid double-triggering their common notes. The saved D3s came from Glasshouse and the P-85. They release at relative frames 96,000 and 111,439. A cable edit leaves a chord on guest A while its releases go to B. The last C4 releases 1,800 frames beyond the cut. The take contains no artificial key-up.

**Events** · The `source` table is 0 Glasshouse, 1 P-85, 2 APC, 3 Web. All are simulated. `origin` names the original score row or cue, zero for live input. `id` is the take row identity. MIDI uses decimal `status,a,b`, including CC64, CC74 and Program Change. Port 0 is playback, 2 echo, 4 direct MIDI. For direct calls read `kind,target,value` instead. Tempo is milli-BPM, selections are prepared tokens and parameters use −10000…+10000. Direct changes generate no MIDI. The two bell echo messages are already present.

| Relative frame | Expected delivery |
|---:|---|
| 0 | P-85 sustain 127 after loading the three held keys |
| 192000 | Tempo → instrument 11 → effect 21 → group 1 → Sweep −8000 → PC42 → CC74 96 → C5 |
| 212417 | Row 23, APC CC1 112. Absolute 308417. Colour 3928, feedback 1909, pan 7638. |
| 220800 | Sweep takes over with pan −4000 |
| 249600 | Sweep 0 → bass D2 release → E4 attack |
| 768000 | A4 on the switched setup |

[`take.sqc`](fixtures/take.sqc) is also editable with the R04 player. This projection retains ordered frames, MIDI bytes, channels, MIDI source tags and direct cue values. It keeps the merged MIDI input on track 0. Splitting it into tracks reordered the bass release at 249600. In this example MIDI channels 0, 2 and 5 identify the original tracks. Use the CSV for original ports, IDs and direct callers. Load the starting state separately. The SQC1 file is a projection of the shipped take only.

## Capture contract

[retrospective.hpp](../include/mini/retrospective.hpp) is an optional C++ companion. The existing two-bar `capture()` remains available. [engine.cpp](engine.cpp) wires the actual sequencer callbacks to a single selected input.

- Give `Retrospective<Project,N>` a small value snapshot or a stable pinned handle. Call `begin` at the starting downbeat before input. Use `Sink::boundary` to pass `boundary(mark,live,complete)` before any new downbeat deliveries. Clock marks include silent bars. `seek` consumes no played time. Begin a new history for a new transport run or clock rebase.
- Push `Gesture::midi(output)` and `Gesture::cue(cue,source)` in observed order. The caller chooses this tap. No automatic self-recording. Report upstream loss with `gap()`. A held-key overflow marks the snapshot incomplete. The test rack tracks depressed keys and pedal separately. No inferred voice ownership or DSP state.
- Between service calls, `history.recover(take,start)` copies only the last eight complete bars into caller storage. `inspect()` previews the window. `TooShort`, `Missing`, `Overwritten` and a destination that is `Full` all preserve the prior take. `Window.lost` counts required rows displaced, while `overwritten()` includes harmless evictions. The incomplete bar also consumes capacity.
- A single writer edits with `Take::add/update/erase`. Iterate `visit(begin,end,callback)` in stable frame and ID order. A seek in the source cannot reorder the take. [HeldKeys](../include/mini/retrospective.hpp) matches repeated strikes oldest first on source, channel, key, track and port. Its accounting emits nothing.

## Evidence and bounds

- [checks](check.cjs) compare native and WASM with maximum service spans 1, 17, 47, 48, 64, 127, 1024 and 1008000 frames. All 60 rows match the observed slice and the restored final state matches the live snapshot before bar 10. All 49 straight R04 callbacks and the R05 takeover were checked. [Boundary tests](check.cpp) cover silence, fractional tempo, seeks, ID ties, input gaps and ring wrap.
- The 64-row test ring receives 72 events. Eight older rows roll off harmlessly, including the first D3 attack. Sixteen extra moves in bar 10 evict 14 required rows. The missing-downbeat case leaves three continuous complete bars. Recovery resumes after eight complete good bars.
- Compiled `-Os` for Cortex-M33 softfp and Cortex-M0+. Both report 8,352 B history including nine marks, 3,088 B take and 592 B per test rack. Player 77,616 B, optional cue track 10,272 B. No heap in the tap. The desktop test’s independent reference trace, browser and file adapter are outside these sizes. No hardware deadline, PSRAM, flash or SD performance claim.
- Inputs are local R03 `0ed33b0`, [glasshouse-1](../r04/README.md) `b7df872` and [the sweep-1 takeover on A](fixtures/sweep.csv) from `labs/dsp-vm b7aeb688baa3`. [prepare.py](prepare.py) verifies the pinned files. Use `node r24/check.cjs --update` only to regenerate a revised fixture. No signal was rendered. An eventual sound renderer must define how to initialize oscillator phases and effect memory for already-held keys.
