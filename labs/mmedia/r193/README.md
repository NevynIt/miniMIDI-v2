# R193 • mMedia Circuit slice recorder

[Open on Labs](https://ai.dweomyr.it/minimidi/mmedia/assets/recorder.html) or open the portable Recorder.html. The authenticated route redirects anonymous requests to Cloudflare Access. The running Labs origin on port 8107 served the exact snapshot and passed muted Chromium through the mMedia link. No login, physical MIDI or device test.

Select A or B, choose a slice, set pitch and filter, enable sound and press Play. Stop cuts the current take. Mute also disarms playback and persists across Labs. Connect MIDI is optional and receives notes on any channel, cycling slices from C. The four slice choices and Play simulate these gestures. No MIDI output. Load a standalone Circuit WAV or choose an original Tracks or Rhythm ZIP or extracted Pack folder and then a numbered PCM file. Each choice replaces the selected slot in memory only. Save new WAV downloads a two-second rendered mono take. Local originals and browser files never go to a server. Native tree export remains a desktop function. See [R202](../r202/README.md) for ZIP limits.

## Desktop workflow

From staged r193/ use Node 22 and Python 3.11+. The checkout needs PYTHONPATH pointing to the R187 and R189 handoffs. No npm dependencies for rendering. Use trusted local paths with stable private parents.

1. For a portable SF2, Decent Sampler or prepared selection, run `node prepare.mjs ../Synthetic Prepared.dspreset /tmp/new-kit 0 60 99` with an unused destination. Substitute your own source folder and relative filename. The last three inputs are preset ordinal, MIDI key and velocity. R142 prepares octave levels and reopens them via R134/R12. Original files stay intact. The new directory includes a portable preset, relative Waves and a separate four-second 48 kHz mono Take.wav. This audition collapses stereo and fixes instrument choices. It is not a full instrument export to Circuit. Unsupported mappings fail. Source limit 128 MiB, preparation budget 64 MiB.
2. Select an existing archive-relative PCM target. Example recipe.json for the Novation Rhythm factory ZIP, using one tentative session block with an explicit default sample number

```json
{"target":"Rhythm/00_Circuit Rhythm Factory Pack v1.0/PCM/00_Lo-Fi Kick 1.wav","session":"Rhythm/00_Circuit Rhythm Factory Pack v1.0/Sessions/00_DN 1.ncs","block":0,"default":81}
```

3. Run `python3 kit.py Rhythm.zip recipe.json`. Read the replacement hash, full-tree digests, range, skipped hits, padding, potential trim and losses. To flatten a portable recording instead use the same target with only `"events":[{"slot":0}]` and append `--recording /tmp/new-kit/Take.wav`. If acceptable repeat the exact preview command adding `--accept PRINTED_DIGEST --new NEW_TREE`. Recomputed consent binds recipe, source tree, external recording and output. R187 creates a fresh verified tree. Existing destinations fail. Keep the original ZIP and recipe for reversal. No companion files in the tree. Check rights before sharing.
4. Either model accepts a custom events list instead of session/block/default. A standalone render uses `node run.mjs folder plan.json new.wav` with files named 0.wav through 127.wav and a plan containing frames and events. Example

```json
{"frames":48000,"events":[{"slot":0,"at":0,"loop":true,"gate":24000,"choke":1},{"slot":0,"flip":1,"at":12000,"pitch":-3,"velocity":105,"slices":4,"slice":1,"start":5,"length":800,"reverse":true,"loop":true,"gate":30000,"attack":60,"release":500,"filter":0.4,"drive":2,"choke":1}]}
```

All offsets are zero-based. Time, gate, attack, release, start and length use frames. Slice widths round down, start is inside a slice, pitch uses semitones ±36 with linear interpolation, flip 255 inherits slot. Nonzero matching choke groups cut at the new hit. One-pole low-pass coefficient (0,1], tanh drive 0–20 with zero bypass. No anti-alias guarantee. Recording captures the rendered bus only, never mic input. Native saves retain exactly the original length and header bytes 0–43. Only [44, EOF) can change. Saturation and truncation possible. Every existing reference hears the replacement.

## Evidence and bounds

Run `python3 -B verify.py /tmp/minimidi-circuit` with [Rhythm.zip](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986) and [Tracks.zip](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738). results.txt records hashes, timing, memory and four fresh-tree comparisons. browser.txt covers simulated MIDI and silent UI. The hosted check uses browser.mjs with the origin URL and optionally a temporary fixture root containing Rhythm/PCM/00_test.wav and Tracks/PCM/01_test.wav. Run from the lab with Playwright installed. No vendor data included.

128 Rhythm and 192 Tracks WAVs checked. Native first-slot S16LE 48 kHz replay byte-exact in both modes. Preload used 33530 and 96002 source bytes in one read each. Streaming used one 2048-byte cache per source, 17 and 47 reads. Cold disk latency unmeasured. Desktop Pack assembly still buffers the tree. Input staging, interpolation and envelope preparation happen before mix32. Mixer takes up to 16 staged voices touching a block, 32 frames maximum. Output allocated upfront. Real-time scheduling and firmware budgets untested.

R189 Rhythm projection yielded 4741 candidate micro-hits including 2087 explicit flips. Assumes center 72, six low-to-high ticks per sixteenth, straight forward timing, gate ticks and literal velocities. No inferred lane defaults, probability, sync, swing, automation, Grid FX or Tracks sequence decoding. This is a slice audition. No firmware, hardware acceptance or sonic equivalence claim. Shared checks 1, 2, 4, 5 and 6 have partial software coverage. No transport/page-follow changes.

Pins are R187 7846e4d847fe, R189 31d6b49c3223 and mMedia R142/R134 inputs from the same mMedia checkout at 31d6b49c3223. MIT NevynIt software and original synthetic sounds. Vendor Packs remain separate. See visible demo credits and LICENSE.
