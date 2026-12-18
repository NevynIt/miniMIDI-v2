# Studio sequencer · ready

**All three imports match.** Use `train.hpp`, `project.hpp` and `page.html` (as `parts/sequencer.html`). Keep the existing Ensemble `editor.hpp` and reduced player unchanged.

The current `band.cpp` handles both transport details. Keep calling `train.tick(seq,ms)` while stopped for note releases, committed echoes and live arp. Keep `lead()` before `score stop` so the pending arrangement is cancelled before rewind. Global `halt` can use panic.

## Integration

Clear the old voices first. Set preset 2. `studio::Train::start(seq)` loads After Hours (song 1), selects the intro and plays at 112 BPM. The shell's `resume(seq)` entry point is also here. Use it when song 1 is already loaded at the beginning. It starts the intro without replacing edits or tempo. For manual project recall use plain `seq.play()` to keep the restored track selection.

`section()` is the zero-based current bar (0–15). `lead(seq)` only cancels the upcoming arrangement. Call it before manual scenes, pattern launches/chains, overdubs, Capture, changing songs, stopping or recalling. The conductor may occupy all eight request slots. Grid edits, mute and tempo changes can stay automatic.

For bank 0 try tracks 1–4 → Kit, 5 and 7 → B, 6 and 8 → A. For bank 1 route 5–8 to A. Keys A → A + Record makes overdubs easy. The shell owns the wiring. The fragment reads `s.show`, flags 32/128 on rows 0, 1, 10 and the eight destination bits for each track. Its keyboard selects A or B without changing any wires. `#patchbay` opens the routing matrix. Optional `Ensemble.register` saves only the current view.

Try **Night Train → Take control → Pluck → Overdub**. Tap D, F, A on the pads, end the take, then mute and unmute the new pass. Save and recall the project, press Play and try Undo take. For custom routing use Patchbay. The shell's `arp` shortcut currently rewinds the player and replaces the Keys A route.

## Project payload

`studio::saveScore` and `studio::loadScore` use the contracted signatures. Use the enclosing CRC and keep the player quiescent for the call. End any free take first. Silence the previous sound, cancel the conductor, then restore. Recall keeps the sink attached and the score stopped at the beginning of its selected slots. A failed stream read returns false and resets the partial player. Save the preset, routes, arp destination and play state separately. The score contains the arp settings.

SQP1 uses explicit little-endian integers and a single forward pass. The reduced payload is 877 fixed bytes, 10 per pass and 21 per row. After Hours occupies **3,502 bytes** and the 256-row, 16-pass maximum is **6,413 bytes**. Each callback transfers at most 29 bytes. No seeking, heap, static scratch space or duplicate player.

This adapter depends on the v1 standard-layout player's first member, `mini::detail::State`, for pass assignment, stable IDs, chain selection and serial counter. The wire format excludes native structs, padding, pointers, current transport time, held notes, queued events and history. The normal row insertion path checks musical limits and rebuilds the slot index.

## Checks

From `labs/sequencer` run `studio/check.sh` with an optional path to the Ensemble snapshot. `NATIVE_ONLY=1` skips Chromium.

- The 1 ms, batched and preloaded runs matched all 2,667 original solo events over 69 seconds, including frame, order and ID. Starting a preloaded score also preserved an edited kick and tempo.
- All six example scores round-tripped. A five-bar replay of a custom take with a CC curve, swing, echoes and seeded repeats matched all 353 events. Stop drained both echoes and suppressed the next step.
- GCC and Clang passed the native suite. Project tests also passed with AddressSanitizer and UndefinedBehaviorSanitizer. Coverage includes copied take groups and undo, muted passes, chains, disabled parts, free timing, mixer, arp, pool limits, truncated streams and invalid records.
- Offline Chromium exercised the fragment against the native reduced player at 1160 and 350 pixels. Checked the preset, takeover, step editor, scene, overdub, keyboard port through release, undo, recall, routes, Patchbay navigation and disconnect. Only the test harness supplies the shell and route masks.
- The Cortex M0+ compile-only probe at `-Os` reports 3,126 bytes of text, zero data/BSS and individual stack frames of 80 B save, 224 B load and 256 B arrange. Callers, callees and interrupts are extra. Train occupies 16 bytes. No board access or physical tests here.
