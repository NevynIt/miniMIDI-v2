# R06 · Change the wiring on a beat

**Bar 4 moves both cables in one revision.** The new guest receives PC42, CC74 and C5. The old guest keeps A3 + C4 + E4 because its releases go to the new guest. The bass continues for another two beats. The previous bus leaves a short Return tail.

[Bindings · wiring-1](bindings.json) · [Score deliveries](results/trace.csv) · [Processing boundaries](results/windows.csv) · [Group edit](group.hpp)

| Path | At the switch | What follows |
|---|---|---|
| Straight | Glass + Echo, guest B and mono bus B | Three releases to B, then A4. A keeps 57 + 60 + 64. |
| Pending | Guest B is absent. Its cable is pending. Bus B is live. | B misses PC42, CC74, C5 on and off. Reconnecting delivers nothing. Its first traffic is the three releases and A4. |
| Jump 2 → 9 | Skips switch, fade and D3 release | A4 lands once on Felt + Room, guest A, centred, with D3 held. The bell release and echo attack still arrive at 102,000, echo off at 120,000. |
| Recovery | Same switch as straight | An isolated loop fills, Panic clears it, wiring changes during mute. Resume waits for a new G4. |

## Replay locally

From `labs/patchbay` on `labs/patchbay`. The check uses the two local Git objects pinned in [bindings.json](bindings.json). It extracts into ignored `build-r06/` and never runs a sibling checkout's build. Bash, Git, tar, Python 3.10+ and a C++20 compiler suffice for native.

```sh
bash r06/check.sh
FULL=1 bash r06/check.sh
```

The second command adds ASan, UBSan, Emscripten with Node and two Arm object builds. Both commands compare generated CSVs against the committed evidence. The runner has memory sinks only. No playback, capture, bench, SD, firmware or library access is needed.

- [replay.cpp](replay.cpp) loads the actual 2,618-byte R04 `switch.sqc` through the pinned C++ sequencer. It advances 921,600 frames straight. Jump advances 96,000, seeks to sixteenth 128 and advances 48,000. The clock comes from the player on each callback.
- R05's generator checks the four R04 fixture digests. The runner uses R05's step receiver on the fixed slot, including its **routed** CC74. [verify.py](verify.py) independently compares callbacks to `glasshouse-1` and control values to `sweep-1` board A. All 49 straight and 15 jump rows agree at both widths. Two 49-row variants change only local conditions. Native and Node WASM logs matched byte for byte. Both sanitizers and the existing routing tests passed.
- The [Fixed16 engine](../src/engine.cpp) runs the actual connections, source inserts, delay queues and Panic latch. Instruments and effects are deterministic test doubles. Guest key sets live at the receivers. Cable edits never inspect them. No physical timing or listening result is claimed.

## Timing for integration

Use `run,order` in [trace.csv](results/trace.csv). Frames are absolute, zero based, at 48,000 Hz. A quarter has 2,880,000 score ticks. For a window starting at F, deliver at `frame − F`. The default width is 48 frames (1 ms). `tick` is the R04 cue tick or MIDI position. `reached` is the actual transport tick at delivery. Direct and MIDI IDs have separate namespaces. The jump row is a marker. `to` is empty for direct cues and discarded traffic. Guest columns show held keys after each delivery. Divide Colour, feedback and Pan by 10,000 for the R05 ratios and balance.

| Event | Absolute frame | Score tick reached | Local tick at 48 |
|---|---:|---:|---:|
| Felt 10, Room 20, group 1 = 0, centred | 0 | 0 | 0 |
| A receives chord, independent bass starts | 264,000 | 31,680,000 | 5,500 |
| Switch, orders 17–24 | 288,000 | 34,560,000 | 6,000 |
| Colour authored at 34,572,345 | 288,124 | 34,572,400 | 6,002 + 28 frames |
| Pending guest B online | 302,400 | 36,000,000 | 6,300 |
| Chord releases to B, then A4 | 316,800 | 37,440,000 | 6,600 |
| Bass off | 345,600 | 40,320,000 | 7,200 |
| Pan reaches +8000 | 403,200 | 46,080,000 | 8,400 |
| Bar 9 A4 straight | 864,000 | 92,160,000 | 18,000 |
| Bar 9 A4 via jump | 96,000 | 92,160,000 | 2,000 |

**Order at 288,000** · tempo 100,000 milli-BPM → instrument 1 = 11 → effect 1 = 21 → group 1 = 1 → Pan −8000 → PC42 → CC74 = 96 → C5. Pan steps by 2000 every 14,400 frames for eight intervals. Colour at offset 28 of 48, or 60 of 64, is applied within its window.

Use the prepared insert and local port IDs in [Group::select](group.hpp). Stage Echo and replace both `track0 → guest` and `fx1 → bus` in one draft. Check the return code. One `begin()` activates revision 2 before that window's traffic. The fixed slot also receives every track 0 message. Track 2 stays on bass and track 5 on bell. The switch is aligned at both tested widths, including tick 4,500 at 64 frames. The fixture requires a processing boundary for structural edits. Mid-window routing and loading an unprepared program remain untested.

The separate empty-input test moves the group with zero MIDI messages. Giving the new mono leg a MIDI destination fails validation. Revision 1, both A cables and Room remain active. Repeating the valid move succeeds.

## Follow the Return and recovery

Filter [windows.csv](results/windows.csv) by `width,run`, then read `patchTick` from zero. Each row samples the start of a selected window, with the final guest sets and message counts for that window. `revision` counts active wiring plans. `action` records every structural change, seek, Panic and Resume. Both widths are included.

The silent mono markers use Q15 counts. Each held key supplies 256 in Felt or 512 in Glass. Room adds half of the previous dry sample. Echo feeds back the result from two samples earlier at R05's ratio. `dry`, `fx0` and `fx2` show the input and two output offsets. The final A sample is 1152, the first B sample is 2048 and B reaches 3399 at offset 2. Every bass sample equals 900 from frame 264,000 through 345,599 and zero elsewhere.

Bus A also feeds a separate one-window Return. Its output is halved, counted as `wet`, and summed back into the Return input. At the change the direct A signal drops to zero. The Return keeps 1151 → 575 → 287 → … → 1 → 0, reaching zero at frame 288,528 (tick 34,612,800) at width 48. At width 64 it reaches zero at 288,704. Delay here is one local window.

| Recovery at width 48 | Frame | Score tick | Local tick |
|---|---:|---:|---:|
| Seed isolated MIDI feedback and send bass to Return | 345,312 | 40,291,200 | 7,194 |
| Bass releases during overload | 345,600 | 40,320,000 | 7,200 |
| Explicit Panic | 345,648 | 40,324,800 | 7,201 |
| Remove loop and extra send while muted | 345,696 | 40,329,600 | 7,202 |
| Discard E4 release, still apply Pan | 360,000 | 41,760,000 | 7,500 |
| Explicit Resume | 360,048 | 41,764,800 | 7,501 |
| First fresh attack, G4 to B | 374,400 | 43,200,000 | 7,800 |

One injected test event doubles through a one-tick automatic delay for seven windows. Counts reach 2, 4, 8, 16, 32, 32, 32. The 64 dropped copies belong to this bounded simulation. At Panic the engine flushes both delays and the emergency callback clears local test voices and effect memory. The test checks every port through the mute and on to G4. No old events or samples reappear. An actual external guest would control its own response. Recovery actions are window-relative, so the 64-frame run has different frame stamps.

## Size and limits

Arm GCC 12.2.1, Thumb AAPCS soft float, `-Os`, compile only. Cortex-M33 for RP2350 and M0+ for RP2040 each reserve 42,456 bytes for the Fixed16 engine plus 6 for the group and 2 for alignment. Engine and binding object text total 5,800 and 6,112 bytes respectively. These exclude the player, test rack, stack, drivers and final linking. The routing state fits internal SRAM without the planned 8 MiB PSRAM. Clock margin, linked flash and physical transport latency remain unmeasured.
