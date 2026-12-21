# R04 · Glasshouse

**One score, two arrivals at bar 9.** A4 plays once in both. The headless C++ player delivers these events to a silent test rack.

| Path | A4 frame | Slot 1 + FX 1 | Cables | Pan | Guest PC / CC74 | D3 |
|---|---:|---|---|---|---|---|
| Straight | 864,000 | Glass + Echo | B | 80% right | 42 / 96 | released |
| Jump 2 → 9 | 96,000 | Felt + Room | A | centre | 7 / 28 | held |

The jump skips a literal key-up at bar 3, the switch at bar 4 and the whole fade. The earlier bell's gate and echo still arrive at frames 102,000 and 120,000. The original measurement used silent destinations. Choose **Enable sound**, then **Play straight** or **Play jump** for a browser preview of those deliveries.

## Try it locally

Run from `labs/sequencer` on branch `labs/sequencer`. The fixture revision is **glasshouse-1**. Find its producing commit with `git log -1 --format=%H -- r04/fixtures/switch.sqc`. R03 is `0ed33b0`.

```sh
make r04                       # C++17, em++, Node, Python with Playwright and local Chromium
# Open build/r04/Glasshouse.html directly. No server, device or network required.
make r04-trace                 # same tests without the browser
make cues                      # C++ only
make r04-arm                   # portable objects only, arm-none-eabi-g++
make test parity jump-trace score-test cues-sanitize sanitize
```

Pick **4** to see the downbeat. Pick **9**, reverse the fade by changing From to 80 and To to −80, then apply. Only the straight line changes. Edit the MIDI PC and watch the guest change while the slot stays put. Save, undo or reopen a local `.sqc`. Both paths rerun from identical saved bytes for each comparison. The page uses the supplied 12-bar test bindings and allows up to 320 combined rows. The C++ API accepts other destinations and lengths.

## Consume the fixture

| File | How to use it |
|---|---|
| [switch.txt](fixtures/switch.txt) | Authoring commands for `build/replay`. Append one path from [bindings.json](fixtures/bindings.json). |
| [switch.sqc](fixtures/switch.sqc) | The same score, 2,618 bytes. Feed [project.hpp](project.hpp) a bounded reader. SHA-256 `d85319ad24f09ffabf5d291c7fedb38985c222d1a5afa11e48da40f0f7a5ddca`. |
| [bindings.json](fixtures/bindings.json) | Named test tokens, cable groups, units and paths. The destination owns bindings, readiness, acceptance and readback. |
| [trace.csv](fixtures/trace.csv) | Golden deliveries and receiver state. 49 straight rows, 15 jump rows including one transport marker. |
| [fixture.js](fixture.js) · [check.cjs](check.cjs) | Score author, silent receiver and executable expectations. `node r04/check.cjs --update` intentionally regenerates the four files above after a revision. |

```sh
make native
{ cat r04/fixtures/switch.txt; printf 'play\nadvance 96000\nseek 128\nadvance 48000\n'; } |
  build/replay | tail -1 | python3 -c 'import json,sys; print(json.load(sys.stdin)["out"])'
```

Expect A4 at frame 96000, then E5 off, its echo on, A4 off, echo off. For straight playback append `play` and `advance 921600`. `seek 128` means 128 sixteenths from zero. The 12-bar loop starts again at frame 1,324,800 when played straight.

Use `(run, order)` to preserve delivery order. `frame` is the absolute 48,000 Hz reference frame from zero. For any window `[start,end)` deliver at `frame - start`. `offset48` is `frame % 48` for aligned 1 ms blocks. A quarter is 2,880,000 ticks, a 16th is 720,000 and a 4/4 bar is 11,520,000. Bar numbers start at one. Cue `tick` is the authored tick including laps. MIDI `tick` is transport position at delivery. An off-grid event waits for the first frame reaching its tick.

- **R05** · Filter `kind=parameter,target=1`. Pan has nine values from −8000 to +8000 in 2000 increments, starting at frame 288000 and spaced 14400 frames apart. Target 2, Colour, lands at tick 34572345, frame 288124, offset 28. No new pan value is due when jumping between points.
- **R06** · Apply `routes,1,1` as one group of two cable edits. Track 0 also feeds the fixed slot. At frame 316800 the three releases go to guest B. Guest A still holds 57+60+64. The fixed bass on track 2 releases at 345600. The rack models these two groups only. Pending destinations, Returns and recovery belong to Patchbay.
- **R07 / R18** · Prepare the named programs before play. `instrument,1,11` selects Glass, `effect,1,21` selects Echo. Each is a single direct request. Installation and actual slot changes belong to the receiver. The fixture models immediate acceptance of known tokens.

`kind`, `id`, `target`, `value` describe a direct cue. MIDI instead supplies `track,port,status,a,b,source` in decimal. Port 0 is playback, 2 is echo. `pc` events carry the program in `a`. `jump` marks an external seek and emits nothing. Columns from `to` onward show the **test rack after delivery**, including the current guest's PC and CC74 and held keys on each guest. Empty means unavailable. Recompute this state from inputs when substituting a real destination.

## Same-frame contract

```text
bar 4 · tick 34560000 · frame 288000
100 BPM → Glass → Echo → group B → pan −80% → PC 42 → CC74 96 → C5
```

1. Existing due requests and ordered live inputs keep their transport rules. A known Stop suppresses fresh score events. MIDI Song Position replaces the unserved boundary.
2. While playing, visit crossed direct points in ascending tick order. Break equal-tick ties by **tempo → instrument → effect → routes → parameter**, then insertion ID. Edits keep IDs. Two writes can both arrive. A tempo cue selects internal tempo in milli-BPM for subsequent frame increments.
3. Deliver committed tails in queue order, arp, then patterns by ascending track. Within a pattern, tied MIDI rows keep insertion order, followed by its CC curve. Program Change is ordinary routed MIDI, subject to filtering and recording. A direct slot choice produces no MIDI, routing or recording side effect. Existing one-shot `Op::Cue` retains its MIDI-shaped port.
4. Seeking includes the landing tick. Only points encountered there and later run. Backward and repeated visits play their due rows again. No chase, inferred releases, replay of the gap, reset or implicit Panic. A real request already handed off stays with its receiver. See [R03](../fixtures/r03/README.md) and [Stop](../../orchestration/docs/adr/0002-stop-at-handoff.md).

## Use from C++

```cpp
#include "mini/cues.hpp"
using namespace mini;
static CueTrack controls;
static Sequencer song;

bool prepare(Sink sink) {
  song.reset();
  song.attach(sink);  // send receives MIDI, cue receives CueOutput
  controls.clear();
  if (!controls.span(12 * bar, true)) return false;
  song.bind(&controls);
  if (!controls.add({3 * bar, CueKind::Instrument, 1, 11})) return false;
  if (!controls.add({3 * bar, CueKind::Effect, 1, 21})) return false;
  if (!controls.add({3 * bar, CueKind::Routes, 1, 1})) return false;
  const auto line = controls.add({3 * bar, CueKind::Parameter, 1, -8000, bar, 8000, 8});
  return bool(line);  // retain line.id for update or erase
}
```

One writer. Keep the optional [CueTrack](../include/mini/cues.hpp) alive until detached. `reset()` detaches it. Edit between service calls. `add`, `update` and `erase` return a status and row ID. Enumerate via `rows()` and `row(i,out)`. Direct IDs and MIDI IDs have separate namespaces. `Sink::cue` is synchronous. Copy or consume each event before returning. The core applies tempo locally. All other targets are opaque unsigned 16-bit tokens. Schedule against `CueOutput.frame` and count deliveries via `stats().cues`. A missing receiver provides no acceptance guarantee.

A parameter point uses signed −10000…+10000. A line with `n` intervals has `n+1` separately due points. For `k=0…n` use `at + floor(duration*k/n)` and `start + trunc((end-start)*k/n)`. Each endpoint must be inside the span. No ongoing ramp runs at the receiver. Optional smoothing belongs downstream. The control track can loop independently of pattern slots. A full table returns `Full` without partially applying the edit.

The native / WASM text bridge accepts `cues length loop`, `cue id tick kind target value [duration endValue intervals]` (0 inserts), `uncue id`, `pack` and `unpack hex`. Kind codes are 0…4 in the order above. Each `changes` row begins with the number of MIDI outputs already issued in this call, followed by `frame,tick,id,kind,target,value`. Merge it at that index in `out` as in `actions()` in [fixture.js](fixture.js). Split oversized calls if the monitor reports `clipped`.

## Storage and evidence

`SQC1` stores the control track plus the existing [SQP1 score](../studio/project.hpp). Integers are unsigned little-endian. The 11-byte header is `SQC1, length32, loop8, rows16`. Each 23-byte row is `id32, tick32, kind8, target16, value+10000 u32, duration32, endValue+10000 u16, intervals16`. Follow with SQP1 including the current tempo, patterns, IDs, takes and mixer. Use an explicit row at zero for the starting tempo. Destination memory, held notes, cables and pending work stay external to this file.

`score::save` and `score::load` stream at most 29 bytes per callback. The caller owns framing and integrity. Read into idle storage and discard it on failure. The desktop bridge validates the full input on a scratch player before replacing edits. The core requires no heap or second player.

| Offline evidence | Result |
|---|---|
| C++17, native and WASM | 95 callbacks identical across 9 window sizes from 1 to 112000 frames. All 64 fixture rows reproduced after reload. Edited IDs, over-capacity, truncated input, live ordering, Stop and repeated seeks checked. |
| Regressions | 8,729 existing checks, 564 native/WASM snapshots, 2,735 MIDI events and all 504 R03 rows. Address and undefined-behaviour sanitizers passed. |
| Offline Chromium | Edited and saved the fade, reopened it, rejected malformed input, changed a direct instrument and PC separately, added and deleted rows. Checked layouts from 350 to 1240 px. |
| Portable Arm objects, `-Os` | Cortex-M33 softfp and M0+ both use 77,608 bytes for the player and 10,272 optional bytes for 128 cues / 512 points. Maximum file 38,488 bytes. Aggregate object text 24,380 / 25,576 bytes respectively, before linking. |

No hardware, PSRAM, SD or physical audio path was used. Wall-clock deadlines, flash cost after linking, real slot readiness, DSP smoothing and cable application latency remain unmeasured.
