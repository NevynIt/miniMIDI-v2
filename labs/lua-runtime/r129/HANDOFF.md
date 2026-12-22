# R129 · Two bars of Reed motion

**For APC** · [gesture.hpp](gesture.hpp) is the independent C++20 clip and player. [knobs.hpp](knobs.hpp) borrows the R107 Panel. [learned.hpp](learned.hpp) is an optional generated take. These three files have no browser, file, Lua, allocator, storage or worker dependency. Put one `r129::Knobs k` on the existing musical owner. The two 32-cell lanes occupy 64 bytes, and the complete owner with both banks uses 148 bytes. Discarding an interrupted take changes no live parameter or note.

### Playback on Alpha

1. While stopped call `k.motion.load(r129::learned)` once, or teach it locally. Keep Stock and unrequested playback dry. After selecting Afterglow, choose Play and call `k.motion.recall()` for both lanes. Choose the Device knob bank, Reed, K1 Tone and K6 Send X. R107 opens with this bank and focus.
2. On the musical owner call `k.begin(p)` at the start of the 48-frame block, before any accepted relative moves. It uses 120 BPM and the sequencer's actual position. A step is 6,000 frames. A two-bar take lasts 192,000. If Learn is armed, call `k.motion.learn(source)` after begin on step zero. Use a unique nonzero session identifier. Guard browser operations with the current link generation and `writing(source)` before touching the strip.
3. For an admitted physical encoder CC, wrap the existing event exactly once. Use `k.turn(p, source, cc, value < 64 ? value : value - 128, [&]{ p.event(1,176,cc,value); })`. It reads the applied field back. A hand turn outside its own take seizes only that lane. Send all other inputs down the original path.
4. Call `k.apply(p)` before render. It returns a mask of the writes, bit 0 for Tone and bit 1 for Send X. Only **one** owner writes the fields. If using the R118 revision counter, include motion writes that change the strip in that counter. No feedback into Learn. For a reversed pass use `k.motion.reverse(true)`. Use `k.motion.recall(1)` to return Tone on its next recorded step.
5. On link loss, cancel any pending Learn for that source, call `k.motion.cancel(source)` **before** the boundary and use the existing player session retirement for that link. Never clear the other sources. On Panic, Stop, set change or loss of the timebase call `k.motion.stop()`. Keep Panic and Play entirely in APC. The committed clip survives but stays disarmed until explicit recall.

### Local exercise

From `labs/lua-runtime`, run `bash r129/build.sh`, then `/opt/browser-venv/bin/python r129/close.py`. The inputs are Git objects at R93 `e626a06`, R107 `b5726c0` and R105 `64061fdd9210`. [transport.hpp](transport.hpp) is a runnable owner example. [turns.lua](turns.lua) ends before the player starts. The actual R107 player interprets the 36 relative turns. The [raw edits](results/turns.csv) include a 2,400-frame hesitation, a no-op, a repeated cell and a clipped Send. Run `bash r129/build.sh --export` to replace the header and raw take intentionally.

| First frame | Action | Expected readback |
|---:|---|---|
| 0 | Learn on Afterglow A | 35 changes become 34 cells, including K6 limited to 127 |
| 192000 | Replay over D | Reed opens on A4 in place of D4 |
| 384000 | Reverse on D | Step 31 goes first. An empty cell holds its last value |
| 600000 | Turn K1 one detent at step 4 | 41 → 44. Scheduled 74 is suppressed. K6 reaches 57 |
| 768000 | Start a new browser draft | Three Send changes, local D4 under pedal |
| 806400 | Drop the simulated editor | Revision 1 survives. Tone 44 and Send 106 stay. Send reaches 123 at 816000 |
| 840000 | Lift the local pedal | Independent release, no new attack |
| 960000 | First full detached pass | Only Send follows the old take |
| 1152000 | Explicit local Tone recall | Both lanes follow the old take for another two bars |

[Trace](results/trace.csv) · [Native checks](results/report.txt) · [Real Chromium closure against a local native process](results/close.txt). The link test uses a loopback HTTP stream and stdin EOF, with a second sustained guest D4. Its observed close frame varies. It runs the native reference again at that exact frame. No physical panel, board, USB transport, microphones or speakers.
