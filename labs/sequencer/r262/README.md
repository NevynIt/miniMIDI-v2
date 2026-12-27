# R262 · FW-L04 score editor and window producer v1

[Change the reply](https://ai.dweomyr.it/minimidi/sequencer/edit/index.html) from Sequencer → Demos. Play, check Pause preparation, then flip A/B. The old phrase keeps playing. Finish the edit and watch the next bar change. Undo, then add a pad. Its hit lands 17 frames behind step five of A. The staged index.html also opens offline.

**Question.** Can a score change without blocking or invalidating the player’s current window? Yes with one coordinator, one worker and an explicit handoff between player jobs. The old player sees no partial edits. Late work leaves it playing the old valid revision.

## Consumer contract

Use REVISION on labs/sequencer, path labs/sequencer/r262. Compile edit.c as C11. Include edit.h from C or C++. Supply the verified producer include paths below. The library links R215 and R207. The playback host also links R206, R228 and R243. No runner, WebAssembly bridge, browser or test double required in the provider.

| Producer | Purpose |
|---|---|
| R204/include 1ce55d19, R206 f5dd8a61 | FW v1, epoch and absolute frames |
| R207 86442b88, R215 c8a64a4b | aligned arena, private single-client/worker queue |
| R228 5aea503b, R243 e9dde3ea | applied musical view and immutable P06 window |

1. Initialize an editor with l04_init and a live mm_arena containing four free aligned cells. Zero the worker and draft score before use. Start with no current bank. Assign lengths in ticks and an ordered list of pattern indices. Eight patterns and eight slots maximum. Patterns may repeat. Selected lengths are at least 45,000 ticks each, combined at most 256 quarters of 2,880,000 ticks.
2. On the coordinator, l04_record appends one routed MIDI message. Supply its unique nonzero ID, original 64-bit frame, pattern, local tick, source and exact channel bytes. The caller selects the recording port and converts timestamps. No automatic merging, quantization, monitoring, state chase or generated releases. l04_put inserts or replaces by ID, preserving insertion order on replacement. l04_remove deletes. l04_export copies one row, including its original frame and current edited tick. Export the unedited copy for a pristine take. The struct is a source contract, not a byte serialization.
3. Submit the draft with an absolute aligned earliest frame in the initialized epoch. l04_submit copies the score once into the free bank. The caller can immediately change its draft. Only one submission may be pending. Pass NULL to prepare a one-level undo from the last published parent. Undo publishes a fresh revision. No redo. Canceled and failed submissions may leave gaps in revision numbers.
4. A separate worker calls l04_step once per service turn. L04_MORE yields. L04_OK means prepared. Handle L04_FULL or L04_INVALID at the worker. Cancellation must still run to completion. The coordinator calls l04_apply at a chosen block boundary with a real frame_tick **after previous readers retire**. It polls once. BUSY and EARLY preserve the pending bank. Failure or cancellation retires only that candidate. An accepted complete bank replaces the active one. A due frame is a lower bound. For bar quantization the host must choose suitable boundaries, including after missed deadlines.
5. Pass the borrowed l04_current(editor)->window to p06_play with the applied R228 view. Check for no current bank first. Do not retain the pointer across publication. The coordinator owns all active/parent access and dispatch barriers. Only l04_step runs on the other worker. No unsynchronized third reader, resetting live storage or external access to the private queue. The editor never runs inside p06_play.

## Cue order and limits

Stable order is expanded tick, scene, instrument, effect, route group, parameter, MIDI, then original row order within kind. R04 direct actions remain distinct from MIDI Program Change. Scene cues notify destinations. The arrangement explicitly selects the patterns. Tempo, seeks and Stop belong to R228. R243 retains landing-only playback and handoff rules. Swapping the window neither resets the clock nor chases earlier events. Pre-expand automation points. P06 plays at most 32 prepared events in the whole selected phrase, even if the draft has 96 rows. Oversized selections fail without truncation. No automatic refill or disk export here.

* Bounded calls: one export, one record or edit (up to 96 IDs or shifts), one 3,120-byte draft copy on submit. l04_step handles up to eight row or slot visits. Each first-slot row checks at most 95 earlier IDs. Each inserted point shifts at most 31 earlier points. Maximum 8 × (96 + 1) visits, or 97 turns. Each apply performs at most one explicit poll and one retirement including R215's own poll. No waiting, heap, playback callback, voice or device I/O.
* Arm GNU -Os Thumb soft-float M0+/M33 objects: 1508/1422 bytes text, zero globals, 10744-byte editor, 44-byte worker and 3120-byte draft plus 256 queue arena bytes. Own stack at most 80 bytes per function. See evidence.txt for per-entry reports and hashes. Include queue, memory helpers, memcpy, stack and banks in placement assessment. No linked SRAM closure, inclusive helper stack, atomic qualification, CPU clock, cycles, bus, IRQ or WCET evidence. No strict timing admission.

## Replay

Run **bash check.sh** from the round directory. FIRMWARE defaults to /mnt/data/Firmware. Requires GCC, pthreads, Node, Arm GNU and wasm32 Clang. Each producer manifest and its contents are checked. The staged memory.csv is R92 replay.csv at 7f36d6c6. No online resources, hardware or sleep.

* R92's 68 events are kept in one score, prepared one bar at a time and replayed over 23,040 actual 32-frame calls at 125 BPM. build/export.csv combines played bytes and absolute frames with exported row IDs, diffed byte-for-byte against the original. This also covers a release at frame 17, simultaneous sources and the last frame. No inference from opening held state.
* Native pthread worker and 1,000 reads of the prior window, too-early publication, wrong epoch, cancellation, stale draft mutation, overflow, malformed IDs, 97-turn bound, R04 tie projection, undo and ASan/UBSan. The host supplies the retirement barrier. No multicore hardware claim.
* Native and WASM replay the six bars of golden.csv using real providers. The browser steps the worker and player on one thread. The two phrases adapt R192 Night shift, with R160-style display of applied position. The pad is synthetic. Browser audio previews delivered MIDI. The test uses a null sink and checks hosted bytes, handoff, mute, undo and widths 320/1280.

Refresh from labs/sequencer with the existing desk engine. The service serves dist on 0.0.0.0:8110 behind Access.

    python3 r262/publish.py && python3 tools/web.py
    cd r262
    /opt/browser-venv/bin/python browser.py http://$(hostname -I | awk '{print $1}'):8110

Source baseline 4e3e9ef, architecture 3a51b72, plan 603a5a2. MIT. Shared replay checks cover playback order, applied revision and exact routed event exchange across host/browser and future RP consumers. No firmware changed.
