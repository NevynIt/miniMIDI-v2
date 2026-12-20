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

## Optional score controls

`bind(&controls)` attaches a caller-owned `CueTrack`. It can repeat at its own length alongside the patterns. `bind(nullptr)` and `reset()` detach it. The player applies tempo and hands each timed change to the fourth sink callback. Only the destination knows how a token selects a slot, effect, cable group or control. MIDI Program Change stays in the ordinary MIDI stream. Seeking visits just the landing and later points, including individual samples of a fade. See [R04 for the example, same-frame order and streaming score format](../r04/README.md).

## Recover the last eight bars

The optional [retrospective recorder](../include/mini/retrospective.hpp) accepts one explicitly selected performance stream. At the start of a run, call `begin` with its state. Append observed MIDI and direct actions in handoff order. In the fifth, optional `Sink::boundary` callback, pass the supplied `PlayedBar` and your state snapshot to `boundary`. Each mark precedes the actions at that frame. Use the supplied timestamp even when a single service call crosses several silent bars. Seek does not contribute elapsed bars. Start a fresh history after a clock rebase.

`recover(take, start)` copies the last eight completed bars and the saved starting state. Check its status before using the result. A failed operation leaves an earlier take alone. The R24 [contract and example](../r24/README.md) explain the two time coordinates, held-key accounting and explicit replay. The existing two-bar MIDI capture still works independently.

## Timing choices

At 120 BPM a quarter lasts 24,000 frames. A beat has 2,880,000 musical ticks. Internally each reference frame advances by exactly the tempo in thousandths of a BPM, measured in thousandths of a tick. The fixed meter is four quarter notes. The tempo range is 20–300 BPM. Free tracks keep an integer remainder so assigning a beat count preserves the original wall-time period. Material between frame boundaries sounds on the next serviceable frame.

Requests due now run before new pattern attacks. Incoming messages keep caller order. A bound [control track](../include/mini/cues.hpp) then hands off tempo, instrument, effect, route group and parameter points through `Sink::cue`. Committed tails, the arp and tracks in ascending order follow. Pattern rows break ties by insertion order. Use the same input order and seed to repeat a performance. A delayed service window emits the intervening events with their original timestamps. A hardware deadline already missed cannot be recovered. The browser uses a short lookahead and reanchors after a long tab suspension.

Stop rewinds the local transport, ends recording, cancels pending requests and stops fresh steps. Triggered pairs and echoes finish. An interrupted literal note can carry a recorded release. An absent release stays absent. Panic clears the queues and explicitly releases voices and pedals. The engine does not assign ownership of conflicting notes at a shared external instrument. MIDI Stop keeps position for Continue. MIDI Start rewinds. Song Position Pointer uses sixteenths.

**[Jump](../fixtures/r03/README.md)** with `seek(8 * mini::bar)` for the start of bar 9. MIDI Song Position Pointer `F2 00 01` takes the same path. The next playing window includes the landing tick. A jump leaves the frame clock, run, live controls, sounding notes and committed obligations intact. There is no catch-up. A skipped literal key-up stays skipped, including on a later Stop. A real release at the destination still plays.

Skipped musical requests report `Cancelled`. Requests on or beyond the landing keep their resolved positions. Absolute frame requests keep their deadlines. Stored rows play on each visit. A consumed one-shot request never re-arms. A paused player stays paused. Free loops retain phase. A finished non-looping part stays off until launched. Overdub continues on the same active slot. Changing slot or leaving the part ends its take. An open free first take continues to reject seek. Capture counts played time across jumps and aligns its end to the destination grid.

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

## Night Train on the Pico

The [conductor](../pico/session.hpp) uses public requests to cue one bar ahead. Changing a hit preserves those cues. Taking control cancels the queued group. The [Ensemble editor](../ensemble/editor.hpp) works with the same API on both the full engine and the integrator's smaller build. The hardware page reads the board over Web Serial and can monitor its USB capture stream. All timing, recording and synthesis continue on the board when the page closes.

```text
USB MIDI + serial → core 0 · 48 frames → USB MIDI out
                         │
               256 ordered events
                         ↓
                    core 1 · 64 frames → stereo ring → USB audio in the DAW
```

Core 0 advances the sequencer once per millisecond. USB MIDI leaves at service time. Core 1 waits for 64 published frames, applies only the events belonging to that block in order, and renders 48 kHz stereo. The sound starts at block precision, up to 63 frames early within a block. Song loads reset musical time independently of the shared frame counter. The capture ring holds 1,024 stereo frames. The first USB poll discards stale audio and waits for four milliseconds of new audio. Host playback sent into the board is discarded.

Tracks 1–4 play the [Ensemble percussion kit](../pico/kit.hpp). Tracks 5–8 share the six voices of [Keys](../../usb-descriptors/src/studio.hpp). The USB lab's [DSP-VM snapshot and credits](../../usb-descriptors/dsp-vm/NOTICE.md) supply the reference program, gain and tuning tables and voice allocator. The [demo mixer](../pico/sound.hpp) adds a short stereo delay. The Pico uses Fixed16 with 32-bit phase. Keys reserves its vectors at boot. The sequencer itself uses fixed storage.

| Night Train release | Main RAM through `__end__` | Of which `.bss` | Space to `__HeapLimit` before boot allocations |
|---|---:|---:|---:|
| RP2040 | 235,620 B | 101,972 B | 26,524 B |
| RP2350 ARM | 227,444 B | 101,244 B | 296,844 B |

Arm GCC 12.2.1, Pico SDK 2.1.1, Release. The totals include code copied to RAM. Each core has a separate 4 KiB stack. The [read-only FAT12 drive](../../usb-descriptors/pico-drive/) stays in flash. The engine alone occupies 77,568 bytes on Arm and 77,576 on the host. The private prototype USB ID is `CAFE:4111`.

Both UF2s passed picotool, address, family and embedded file checks. The native and WebAssembly performances matched across 1,645,760 stereo frames at 112 BPM. Peak magnitude was 13,758 of 32,768 with zero clipped samples or queue overflows. The browser test used the real native engine behind a test serial link. A separate AudioWorklet test measured sound from the WebAssembly build. **Physical USB enumeration, sustained audio, timing, input jitter and stack headroom remain unmeasured.**

To check a board, read peak tick and audio times, late ticks, USB MIDI drops and capture underruns at the foot of the controller. A tick has 1,000 µs and a sound block about 1,333 µs. A serial terminal can also use `?` for help, `.` for stats, `1` then `m` to drop the kick, `b` to launch a variation and `j` to reload. Close the other serial controller first.

## Lineage and limits

The [original miniMIDI work by Jill / NevynIT](../BRIEF.md#original-work) at `0554c951` sketches BPM, PPQ, slots, active notes, delta lists and looping envelopes. The early task bodies were empty. [Orbit](../examples/grooves.cpp) uses [a delta-list adapter](../examples/delta.hpp) with a triggering note, transposition, velocity scaling, clipping, zero for stop and `0xffff` for loop. This recovers the playing idea without assuming a binary flash layout. The later callback queue's due-time draining survives in a bounded queue of typed obligations. Keeping future steps in editable patterns lets a player change an upcoming beat without retracting sound already delivered.

This experiment handles short MIDI messages. The selected surface, serial protocol, Web Audio instruments, Web MIDI device selection and simulated audio looper are adapters. The optional sibling integration requires the surrounding Labs tree. Production Patchbay wiring, physical controller layouts, SysEx, SD persistence and audio sample recording remain separate work.
