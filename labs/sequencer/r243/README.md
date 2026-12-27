# R243 · FW-P06 prepared score player v1

[The missing switch](https://ai.dweomyr.it/minimidi/sequencer/player/index.html) lives under Sequencer → Demos. Play Night shift, then choose its jump. The reply starts on Glass in the loop and Felt after the jump. Use Enable sound for a synthesized preview or inspect the rows silently. The two Glasshouse paths show a longer fade and a literal release skipped by a jump. The staged index.html works offline.

**Question.** Can one bounded block job deliver prepared cues in order across scene launches, jumps and loop wraps without an editor or storage on its call path? Yes for the envelope below. The same code produces the native and WebAssembly traces. No hardware qualification.

## R262 import

Source on labs/sequencer at the revision in REVISION, path labs/sequencer/r243. MIT. Compile player.c as C11. Include player.h in C or C++. Supply these staged paths, all verified by check.sh.

| Include directory | Producer | Role |
|---|---|---|
| R204/include | Probe Hub 1ce55d19 | FW-T05 v1 |
| R206 | Sequencer f5dd8a61 | epoch and absolute frames |
| R207 | Audio Buffers 86442b88 | link memory.c for mm_output |
| R228 | Sequencer 5aea503b | accepted P05 view |

Use one R206 tick and one P05 view per 32-frame interval. Pass the same immutable view to consumers. See fixture.c for a complete caller. Example with optional metronome disabled and separate caller-owned objects follows.

    p06_batch output;
    int result = p06_play(ready, transport, NULL, &output);
    if (result == P06_OK || result == P06_EMPTY) {
        /* Publish output by value before reusing storage.
           Absolute event frame = output.time.block.first + event.offset. */
    }

* R262 prepares a complete immutable p06_window outside playback. Swap the pointer between calls, retain storage through return and supply a revision for consumers. No mutable cursor, allocations, queues, I/O or parsing. A window is a whole finite phrase or repeating phrase anchored at tick zero. Longer arrangements need a separate preparation policy. No hot editing, background refill or binary serialization here.
* Length is 45,000 to 737,280,000 ticks (1/64 through 256 quarters). At most 32 points, each tick in [0,length). Expand automation to discrete points in advance. Sort by tick, then scene, instrument, effect, route group, parameter, MIDI. Keep insertion order within each kind. MIDI channel messages pack status, a, b with a zero spare byte for PC and channel pressure. Target and direct action values are destination tokens. Scene is a launch notification, not a nested graph or a change to the active window. Prepare scene contents separately. Apply tempo to P05 first. Program Change stays in MIDI.
* On an accepted P05 view the player reads the exact open previous and closed current interval for each running frame. A jump tests only its destination. A wrap delivers the previous lap's tail before tick zero. No chase, inferred release or Panic. Stop suppresses fresh output. Previously accepted work remains at destinations. This provider owns no gate/echo queue. Explicit note-offs are score events. Cursor reports the last applied local tick at offset 31, saturating at length for a finished one-shot. Running reflects transport. For R160-style page follow, use cursor and the surface's step size only while running.
* Optional click needs a dedicated current-block R207 writer. The scheduler calls mm_advance, acquires once, invokes P06, then publishes exactly once. Meter comes from P05. Offsets carry 12000 on beat one, 6000 on other beats, zero otherwise. The click has its own 32-sample track independent of cue capacity. Skip the call or pass NULL if acquisition fails under the caller’s policy. A successful empty window still permits a click.
* P06_OK includes blocks with no due events. P06_EMPTY is a valid zero-count window. Missing or invalid input gives P06_INVALID, missing/stale writer P06_TRACK, and a 33rd due event P06_FULL. On errors count is zero, other output fields are invalid, click storage untouched. Discard the batch. No partial handoff, retry loop, retained pointer or automatic catch-up. Caller must provide a genuine P05 view and valid non-overlapping storage. Repeated evaluation is deterministic, so publish once.

## Replay

Run **bash check.sh** in the source or staged directory. FIRMWARE defaults to /mnt/data/Firmware. Requires GCC, Python 3, Node, Arm GNU and wasm32 Clang (WASM_CC override). Compare golden.csv with build/reference.csv, native.csv, wasm.csv and safe.csv in build. Native sanitizer run includes ASan and UBSan. No sleep or playback. See evidence.txt for measurements and hashes.

| Case | Expected rows | Reference |
|---|---:|---|
| 0 | 28 | R192 Night shift bass, reversed transposed reply, wrap at 192000 frames |
| 1 | 29 | Seek at 24000 into scene 2, next wrap at 120000 |
| 2 | 60 | Glasshouse switch at 288000, off-grid colour at 288124, A4 at 864000 |
| 3 | 15 | Jump from bar 2 to 9, A4 at 96000, earlier actions skipped |

oracle.py uses independent step arithmetic and the SHA-pinned R04 trace (b7df872a, staged r04.csv). The projection includes selected MIDI rows, the direct changes and all pan samples. It excludes other voices and committed echoes. CSV kinds 0–5 follow player.h. Kind 6 records R207 impulse observations before same-frame event rows. The preview uses short tones and instrument changes. It does not emulate rack effects or held voices. R47 checks a separate launch once at frame 368640 while freewheeling. Other tests cover 44.1 kHz, offsets 31/0, exact, between, backward and repeated seeks, parked Stop, capacity, malformed order and stale leases.

Refresh from labs/sequencer after check.sh with the existing desk engine and web assets.

    python3 r243/publish.py && python3 tools/web.py
    cd r243
    /opt/browser-venv/bin/python browser.py http://$(hostname -I | awk '{print $1}'):8110

The existing service serves dist on 0.0.0.0:8110 behind Access. Browser verification covers the menu, matching served bytes, four routes, null sink opt-in, mute and Stop at 320 and 1280 px.

## Qualification boundary

Source baseline 5aea503b, architecture 3a51b72 and plan 603a5a2. Shared ordered control, jump, applied cursor and render behavior applies to browser, host and RP consumers. No firmware changed.

One job per 32 frames (2/3 ms at 48 kHz), up to 32 validation rows, 32 offsets, at most two range searches per offset with six probes each, up to 32 accepted events total plus one overflow detection. One optional mm_output call and 32 sample writes. No voices, heap or persistent player state. Window 400 bytes, output 552, borrowed P05 view 792. GCC -Os soft-float Thumb M0+/M33 objects 1004/916 bytes text, zero data/BSS. Footprint links including mm_output and compiler helpers 2104/1744 bytes. Own stack 168 bytes plus range 40/24. Place code, helper routines, immutable inputs, track, output and stack in SRAM. These are footprint links, not boot images. Inclusive library stack, actual clock, DMA, peer interference, emulator counts and WCET remain unmeasured. Strict timing unqualified.
