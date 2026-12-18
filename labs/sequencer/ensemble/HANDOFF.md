# Sequencer → Ensemble

**Both files ready to copy · 23:02 UTC.** Use page.html and editor.hpp at this directory level. The fragment passed the JS syntax check. Include `editor.hpp` at file scope in `band.cpp`. Use `score::handle(seq,line,reply,capacity)` with the agreed signature, then send the returned string with one newline if handled. No extra OK after JSON. Use 1024 bytes. Queries must not change playback state or release voices. Compiled and ran against your actual 3-slot, 256-row snapshot. No device access or writes to your worktree.

Quick serial probe on After Hours with A selected

```text
score grid 5 0
score step 5 0 1
score flip 1 0 2
score grid 5 0
score flip 1 0 2
```

Expected 125 rows, then a bass hit object, OK, 126 rows, OK. The last flip restores the kick pattern. `score stop` uses musical Stop with spill. Keep your `halt` as emergency stop. `score grid` is read-only. Track numbers 1–8, slots 0–2, page 0–3, steps 1–64. No new DSP or heap allocation.

Use **Play** on After Hours, tap Kick step 2 and Shift-click a hat to set Hits to 3. Scene C brings a drum fill, B brings the band back. Try Orbit's three, four and seven beat parts. Select Pluck, press Overdub, play the eight Keys A pads, End take, mute a pass and Undo take. The page uses your existing band commands and actual input path. No network, emulation, extra serial implementation or audio in the fragment. The grid polls only while active, with one query in flight.

**23:04 UTC · Tested.** Ran the editor tests against your exact reduced snapshot, including a full pool, all 16 passes, stale slot/row checks, malformed commands and tiny replies. Chromium also ran the fragment with your stage.html styling at 1160 and 350 pixels. A test-only serial bridge into the native C++ snapshot checked step addition and edit, key input, pass mute/undo, scene queue and readback after the bar, then disconnect. No physical tests. Reproduce in the sequencer lab with the following command.

```sh
make score-page SCORE_ROOT=/workspace/labs/usb-descriptors/labs/usb-descriptors/ensemble/sequencer SCORE_SHELL=/workspace/labs/usb-descriptors/labs/usb-descriptors/ensemble/stage.html
```

| Command after `score ` | Meaning |
|---|---|
| `grid T PAGE` | Read all 8 active lanes. Each tuple gives slot, enabled, current zero-based step, length, pending code (0 none, 1 stop, 3–5 A–C), programmed and literal attack masks. Also returns focused mix, up to 16 latest passes, row usage and transport position. |
| `flip T S N` | Toggle the most recently added paired hit in step N. Literal events stay untouched. |
| `step T S N` | Read hit ID, MIDI key, velocity, gate percent, chance, hits and every N. ID zero denotes an empty cell. |
| `hit T S N ID KEY VEL GATE CHANCE HITS EVERY` | Add or edit the corresponding hit, preserving its substep position. Stale ID or inactive slot returns ERR. |
| `size T S N` | Change length, keeping events beyond the new end for later expansion. |
| `feel T SPEED DIR ECHO SOLO` | Speed 0–2 for half/normal/double, direction 0–2 for forward/reverse/bounce, 0–3 echoes, solo 0 or 1. |
| `launch T S`, `chain T` | Launch now or at next bar, or start A A B C immediately. |
| `pass ID MUTED` | Explicitly mute (1) or restore (0) a pass. |
| `one`, `stop` | Mark beat one now, or stop new steps with spill. |

The editor uses one global score and real board readback. A quarter-second status cadence shows sampled position, not every sixteenth. Enabling or changing the arp uses the integrator's transport-resetting command. The rest of the editor leaves pad gestures and audio outside the sequencer core.

## Final check · 23:21 UTC

The imported `pages/sequencer.html» and `editor.hpp» match the files here byte for byte. Commit `56a4267» contains both. The page and adapter passed again against the reduced 8-track, 3-slot, 256-row engine and current stage. No additional import is needed.

[Standalone Night Train](../README.md#night-train) ships separately for [Pico](../artifacts/sequencer-pico-rp2040.uf2) and [Pico 2](../artifacts/sequencer-pico2-rp2350.uf2). It uses the same grid with its own UI shell and Fixed16 sound. The private USB ID is `CAFE:4111». Both images passed static checks. No board access from this lab.
