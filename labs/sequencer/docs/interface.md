# A sequencer with no surface attached

[Play guide](../README.md) · [API v1](../include/mini/sequencer.hpp) · [Example callers](../examples) · [Regression scores](../tests/check.cpp)

One owner advances the transport and accepts edits. The host serializes calls on that owner. Keep snapshots, scripts and displays off a time-critical path. There is no worker thread and no heap allocation in the core. Give the engine static storage on the Pico.

```text
keys ──┬── monitor ──────────────────────────────────► instrument
       └── live arp ───┬─────────────────────────────► instrument
                       └── chosen recording route
                                  │
commands ────► transport ───► patterns and passes ───► playback, CC, echoes
    ▲                 │
    └── state, IDs ───┴──────────────────────────────► audio looper cue
```

The diagram shows one possible patch. A recorder sees exactly one ordered input. The Patchbay can feed keys, an arp, a processed or merged stream, or silence. The core never connects monitoring or records its own output by default. A route change emits nothing. Queued echoes and releases go wherever their output is connected when due.

## Try it in C++

```cmake
add_subdirectory(path/to/labs/sequencer sequencer)
target_link_libraries(my_target PRIVATE mini::sequencer)
```

```cpp
#include "mini/sequencer.hpp"
using namespace mini;

static void receive(void*, const Output& event) {
  // Deliver or copy the event. In an audio callback, use event.frame - blockStart.
}
static Sequencer song({nullptr, receive});

void start() {
  song.reset(71);
  Target bass{4, 0};
  song.add(bass, {0, beat, Midi::note(38, 108, 4, 1)});
  song.play();
  auto armed = song.request({Op::Overdub, bass, When::NextBar});
  // Store armed.id in a controller if you want to cancel it before handoff.
  (void)armed;
}
void service() {
  Frame start = song.transport().frame;
  song.process(start + 48);
}
```

The API is a source contract. Recompile adapters when the private static storage changes. Use named operations and the read methods. The packed storage, CLI command grammar and JSON column numbers belong to this experiment.

| Boundary | Contract |
|---|---|
| Time in | Absolute reference frames at 48 kHz. `process(end, events, count)` reads a sorted, half-open span. `advance(n)` supplies elapsed frames. Continue servicing when stopped so obligations can finish. `advanceStep()` plays to the next sixteenth and pauses. |
| Commands | `Now`, `NextBar`, `AtPosition` in musical ticks, or `AtFrame` at a fixed deadline. Supply unique request IDs or let the owner assign them. Queued work survives a caller leaving. Later launches replace earlier choices for a track and boundary. A scene expands into track requests sharing the same cancellation ID. |
| Observations | `Sink` delivers events and request notices synchronously. Inspect transport and run number, heads, mix, pattern, rows, passes, queue, voices, preview and statistics by value. Poll between service calls. Keep callbacks bounded. The one supported immediate tap is an arp output into `Input::Record`, which emits nothing. |
| Editing | Track, slot and channel numbers start at zero. Each row, recording pass and overdub group has a stable ID for the session. A gate of zero preserves one literal MIDI event. Positive gates reserve paired releases. Live edits invalidate only future triggers. A long gate ties a note across the grid or wrap. |
| Control | The sampled envelope sends 16 stepped or 64 linearly interpolated CC values per lap. Notes, macros sent as CC, and controller movements remain ordered events. A direct change to a setting has no recording side effect. `Op::Cue` hands off to a separate destination. Its acknowledgment is distinct from the sequencer accepting a request. |

## Timing choices

At 120 BPM a quarter lasts 24,000 frames. A beat has 2,880,000 musical ticks. Internally each reference frame advances by exactly the tempo in thousandths of a BPM, measured in thousandths of a tick. The fixed meter is four quarter notes. The tempo range is 20–300 BPM. Free tracks keep an integer remainder so assigning a beat count preserves the original wall-time period. Material between frame boundaries sounds on the next serviceable frame.

Requests due now run before new pattern attacks. Incoming messages keep caller order. Committed tails, the arp and tracks in ascending order follow. Pattern rows break ties by insertion order. Use the same input order and seed to repeat a performance. A delayed service window emits the intervening events with their original timestamps. A hardware deadline already missed cannot be recovered. The browser uses a short lookahead and reanchors after a long tab suspension.

Stop rewinds the local transport, ends recording, cancels pending requests and stops fresh steps. Triggered pairs and echoes finish. An interrupted literal note can carry a recorded release. An absent release stays absent. Panic clears the queues and explicitly releases voices and pedals. The engine does not assign ownership of conflicting notes at a shared external instrument. MIDI Stop keeps position for Continue. MIDI Start rewinds. Song Position Pointer uses sixteenths.

After six clock intervals, follow the measured tempo with a bounded slew. After 150 ms without pulses, freewheel. Stable returning pulses adjust tempo without moving beat one or starting a stopped rig. **This is one** advances the shared bar boundary now. Tracks continue unless explicitly launched. The clock-loss experiment covers one interruption, in line with [the interview](../INTERVIEW.md).

## Capacity and evidence

Eight tracks each have eight slots, one active pattern and an optional chain of up to eight entries. Eight scenes refer to these slots. The common pool holds 1,536 rows of 28 bytes. The recording history keeps the latest 768 messages, with 128 recorded passes across all patterns. Empty laps take no pass space. Capture refuses partial history. Undo removes the latest overdub on the target, including all its passes. There is no second copy of the song for undo.

The player tracks 16 held arp keys, 48 pending requests, 128 active voice records and 256 timed obligations. It reserves a release before starting a generated note and admits echoes in complete pairs. At capacity, inspect the return status and overflow counters. The active-note display can saturate before the tail queue. Literal MIDI remains literal. The browser log retains the most recent 200 entries. Its versioned session records the inputs and commands for replay, including random draws and clock advances. Open accepts up to 60,000 commands, 3 MB and two hours of explicit advances.

**Measured in the Labs container on 17 December 2026**

| Check | Result |
|---|---|
| Native and sanitizers | 8,645 assertions passed with GCC 12.2, including Atlas across eight service sizes, clock loss, downbeat arming, held notes, cancellation, capacity and a 100-lap free loop. |
| Node 22 and Emscripten 3.1.64 | 564 state comparisons and 2,735 output events matched native, excluding pointer-dependent object size. |
| Chromium | All six editors, recording, drag, arp print, Capture, free loop, sync, save/open, simulated cue success and refusal, offline touch layout and WAV export passed. After Hours rendered 459,429 stereo frames including the tail. |
| Real neighbours | Lua 5.4.8 installs Atlas and exits. Native recording adds eight notes then undoes them. [The Prism adapter](../examples/jam.cpp) merges the two lanes using the reference tie order. All 184 events and the Float32 audio at 64 frames per block match the [reference](../fixtures/README.md). |

The desktop benchmark serviced 60,000 one-millisecond windows per score on an AMD Ryzen AI Max+ 395. Single run, GCC `-O2`, no display or audio rendering. Timings vary with host scheduling.

| Score | Events | Peak simultaneous events / obligations / voices | p99 / max service µs |
|---|---:|---:|---:|
| After Hours | 2,464 | 9 / 16 / 10 | 0.17 / 4.09 |
| Full pool, eight lanes, chords and automation | 44,752 | 56 / 48 / 48 | 7.11 / 28.87 |

There were no queue overflows or calls over 1 ms in those two runs. A simulated 120 ms interruption in After Hours left three events late at handoff, the oldest by 4,581 frames. Indexing the active slot cost 3,328 bytes and cut the dense desktop p99 from 14.06 to 7.90 µs in a paired comparison with matching output checksums.

| Cross-build | ELF text | ELF BSS including engine | Engine alone |
|---|---:|---:|---:|
| RP2040 | 69,060 B | 84,216 B | 77,568 B |
| RP2350 ARM | 63,400 B | 83,572 B | 77,568 B |

Arm GCC 12.2.1, Release, Pico SDK 2.1.1. Host engine size is 77,576 bytes. The demo reserves a 4 KiB stack. BSS excludes stack use. Both UF2s passed picotool and page, address, family and magic checks. **Physical timing, USB enumeration, input jitter and actual stack headroom are unmeasured.** The USB demo runs 48-frame windows and forwards messages at service time. `.` gives peak engine time, late windows, overflow and USB drops. USB MIDI transmission does not promise sub-millisecond offsets.

## Lineage and limits

The [original miniMIDI work by Jill / NevynIT](../BRIEF.md#original-work) at `0554c951` sketches BPM, PPQ, slots, active notes, delta lists and looping envelopes. The early task bodies were empty. [Orbit](../examples/grooves.cpp) uses [a delta-list adapter](../examples/delta.hpp) with a triggering note, transposition, velocity scaling, clipping, zero for stop and `0xffff` for loop. This recovers the playing idea without assuming a binary flash layout. The later callback queue's due-time draining survives in a bounded queue of typed obligations. Keeping future steps in editable patterns lets a player change an upcoming beat without retracting sound already delivered.

This experiment handles short MIDI messages. The selected surface, serial protocol, Web Audio instruments, Web MIDI device selection and simulated audio looper are adapters. The optional sibling integration requires the surrounding Labs tree. Production Patchbay wiring, physical controller layouts, SysEx, SD persistence and audio sample recording remain separate work.
