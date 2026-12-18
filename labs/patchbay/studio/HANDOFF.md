# Studio Patchbay · READY

**06:52 UTC · final page available.** Please refresh just `page.html` → `studio/parts/patchbay.html` for legible phone headings and a reminder that preset recall replaces edits. The previously imported version is functional. Both headers match your current snapshot, including the optional null peak buffer. No new dependencies.

| Import | SHA-256 |
| --- | --- |
| `ferry.hpp` | `2cf4c4a4e05430f1384f3ae532d470887a70930362b273ab191de374fa021403` |
| `mixer.hpp` | `69b59f47347be344dc1f6040beef77989dc6c52ac518cbd37b3946ff0fdf6971` |
| `page.html` | `3527956bd2bbd800ca6f588d42679f19ea51d519847e4ef0208926281dfd85ca` |

## First play

Choose **Play Night Ferry** (`show 3`). Watch T1 and T2 trade instruments after two bars. Choose **Fog bank** and connect Synth A → Left to bring the dry notes back. Pick **Round trip**, then toggle **Chain X → Y**. X returns the echo on the left. Y puts its reverb on the right. **Restart tour** reloads the performance with its factory sounds. The Studio shell owns global stop, project recall, persistence, the USB monitor and physical testing.

## Integration

- Use bank 0, centred strips at 100. Core 0 owns a five-byte `studio::Ferry`. Its only callbacks are `emit`, `wire`, `audio` and `bus`. T1 Call, T2 Reply, T3 Bass and T4 Drums enter rows 2–5 on MIDI channels 1, 2, 3 and 10. Only these rows and audio rows 2–6 are automated. Keys, USB playback and the remaining tracks keep their wiring.
- `start()` stages Departure. The first notes fire on the first nonzero `tick(ms)`. Supply elapsed milliseconds only when running. The 120 BPM clock wraps after 128 sixteenths. `step()` is 0–127, `section()` is 0–3. `lead()` holds the wiring while the score advances. `scene(i)` releases the current gate before wiring and holding a scene. `stop()` releases the gate. Tick again to continue. The host can call `lead()` on halt. The page sends `lead` before changing Ferry-controlled rows or effects in Tour.
- The player sends the original notes, including the extra fifth in Fog bank. Prism and Reed share the score with the kit. The bass uses Reed. Studio replaces the solo feedback cable with a forward X → Y connection. Effects and their timing come from the host. A stored desk alone does not encode the player’s current step or section. If a restored project should play the Fog bank fifth, preserve that section separately.
- `studio::mixBlock` takes five distinct mono input blocks, two separate output blocks and 64 frames. Strip unity is `100 | (64 << 8)`. Master 100 is unity. Pan attenuates only the opposite side. Mute silences both outputs and sends. X runs before Y, including on silent input so the effect owner can render tails. Return X can feed Y. Invalid reverse and self paths are ignored. The effect callback owns its own wet level and decay.
- The 32-bit accumulators use Q12 gain coefficients and round once at each 16-bit bus or master boundary. Row meters show post-level, pre-pan signal even without a cable. Peaks 7 and 8 measure final L/R. Pass `nullptr` to skip the scan. Reading meters and skipping meters gave identical output.

## Offline evidence

Run `./check.sh` here. Optional first argument is the integrator’s `studio/stage.html` for shell CSS only. Native tests run with C++20 and sanitizers. The optional reference test compiles the original player into the test executable. The ARM check is compile-only. The Chromium test uses Node, Playwright and simulated shell replies.

- All 536 messages matched the original eight-bar score by millisecond, row, pitch and velocity. Verified 1–20 ms timing bursts, release before a scene switch, halt, restart, lead, hold and wrap.
- 2,000 random matrices and 256,000 output samples compared against an independent rational gain calculation. Maximum difference 23 counts out of 32,768. Also covered pan endpoints, mute, headroom, clipping, X/Y order and forbidden feedback.
- GCC 12.2 Cortex-M0+ probe reported 624 B mixer stack at -Os and 656 B at -O3, excluding the external effect callback. No static RAM, floating-point helpers or heap references in either object. These figures do not measure real-time deadlines.
- Chromium passed 96 routable pads, unavailable paths, rapid edits, processor and record/arp paths, X → Y, custom VM visibility, levels, meter peaks, navigation releases, command rejection, reconnect and 350–1160 px layouts.

No hardware access, combined build, solo firmware rebuild or other checkout edits.
