# R128 · Pulse Reed for the APC player

The preset is [colour.hpp](colour.hpp) plus [live.patch](live.patch). Both are optional. The patch targets the R101 copy at `3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433`. It changes only the R99 sample tap and the existing Live voice path. No new note source, allocator, audio route, transport message or pad assignment.

1. Copy the header into the player's `performance/` directory. Apply the patch from the APC lab root with `patch -p1 < /path/to/r128/live.patch`. For a newer player, match the same hooks around `attacks.mix<2>`, melodic allocation, `quiet()` and the post-filter voice sum.
2. Build with `APC_LIVE_SAMPLES=1` and `APC_REED_COLOUR=1`. Omit the latter to remove the preset. Keep `richReed=true` on strip 2, program 2, with a bound R98 kit and Reed. Both the embedded bank and the larger test bank work. The sample tap follows the actual drum IDs, including tuning. Synthetic fallback drums have no tap.
3. On the music owner, between blocks or before a frame's notes, write one pair. Use the same queue and session checks as other player edits. No other core should write the live object.

```cpp
music.colour.write(r128::preset(r128::Both)); // 112, 112
music.colour.pad(r128::Kick, 96);            // a mapped pad, release ignored
music.colour.write(45, 99);                   // two browser or CC values
music.colour.write(r128::summary(bins));      // optional accepted Delta calculation
music.colour.write(r128::preset(r128::Dry));  // ramp out, keep the keys
```

The pair is **kick filter depth, hat partial depth** in 0–127. Each write replaces both. Each value approaches its target by one step per frame. A later write wins without restoring an earlier setting. Use the separate pair in `colour.target` for feedback. The pad is an example binding, leaving the panel layout to APC. The default is Dry. Panic clears the dynamic state with Live's existing `quiet()` and keeps the selected preset.

**Play it** · Turn down X and Y. Hold D4–F4–A4. On kit 0 play key 36 at 32, 64, 96 and 127. Tap 38 in the gaps. Select Kick, Hat, Both, then Dry without lifting the chord. Mute strip 0 to hear just the changing Reed. The digital tap remains before mute. The body follows the previous frame of the sampled kick and hat. The first 24 ms of each new body stay dry and the sampled breath is untouched throughout.

**Delta is optional** · The offline example supplies eight consecutive 250 ms R126 energy bins from the isolated reference kit, with 8× analysis gain. The simulated peer returns depths 127 and 14 for the full bank. Accept only a complete varied bar and a timely response for its active scene, session and epoch. Keep the current setting on loss or stale data. This does not assign a packet type or change R104/R126.

From `labs/dsp-vm` run `bash r128/check.sh`. The unmodified R99 dry mix checksums are `bab5e634` (flash) and `374d01d1` (stage). Both at depth 112 gives `5a8c8f56` and `44752417`. The [vectors](results/render.csv) include isolated Reed, kit mix and the original score, with 48- and 64-frame parity. Offline only. Confirm the full panel budget before enabling in a travel build.

The [measurements and tests](README.md) cover the on/off build cost, playback levels and browser parity. Budget 168 extra bytes of BSS and 1,648 extra bytes of text in the M33 object comparison. Board timing remains open.
