# R100 · Keep the band playing

**APC Live integration** · [sessions.hpp](sessions.hpp) · [r101.patch](r101.patch) · [Nine exchanges](results/sessions.csv)

[Play the comparison](https://ai.dweomyr.it/minimidi/patchbay/r100/) · [Rebuild the rehearsal](README.md) · [Six score digests](results/takes.csv) · [Safe image comparison](results/links.csv)

Use one player. The existing R101 image already separates USB sessions and guards Record. This change replaces that player's four ownership words with four words in a helper. It keeps R96, R97 and R99 intact. The patch also lets this rehearsal run the unmodified 7abeff1 Panel and Music without samples.

## Apply to the offline integration

From `labs/patchbay/r100`, run `make -j2 core` and `make sanitize`. These extract the local pins and patch only the ignored build directory. No dependency on a sibling checkout, bank on a card, GPIO, USB hardware or PSRAM. All input timestamps are host receipt microseconds modulo 2³². Musical times are zero-based 48 kHz frames with 48 frames per block.

For a separate integration based on `labs/apc-emulator` at `3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433`, copy **only** the header beside `r101/player.hpp`. From that integration's `labs/apc-emulator` directory, with `R100` the absolute path to this folder, run

```sh
cp "$R100/sessions.hpp" r101/
patch --dry-run -p1 < "$R100/r101.patch"
patch -p1 < "$R100/r101.patch"
bash r101/test.sh
```

The test rig does not enter firmware. Keep the existing disabled physical routes. The patch applies to the pinned source. If the owner has advanced the player, review those few call sites in the diff. The two deliberate interface changes are `dispatch(event, host.session(event.origin))` and `retire(p, origin, oldSession)`. In production call `drain(host)` as before. No packet carries authority to choose its own current session.

## What to preserve

- **Keys and panel are separate inputs.** Live sources 0 and 12–19 belong to Keys, 3 and the preview sentinel 20 to the panel, 1 to guest and 2 to PC. Playback keeps 4–11. A focused key uses its original track through a Voice or page change. R96 APC cables 0 and 1 map to Keys and panel. Guest cable 0 maps to guest. PC cables 0–3 map to PC, panel, Keys and guest. An attached APC or dedicated guest can take its port from a proxy.
- **Core 0** calls the existing ingress observer before FIFO admission. Reset its buttons on physical detach. A full lane renews its session while a physically held Shift remains meaningful. Keep the latch independent of queue capacity. Keep one R96 lamp cache per device and paint from the latest complete panel state. Require all 55 writes on remount and retry busy writes.
- **Core 1** polls `service()` even while output is blocked. Let R96 synchronize retirements independently of FIFO space. Remove the departing owner's queued Live events, gates, pedal, gestures and R99 attacks before reusing its ports. Never call `lost()` for an unplug. Keep ordinary musical Stop and the shared effect return unchanged. A whole mixed frame already sent cannot be selectively recalled.
- **Emergency only.** R97 clamps before enqueue. The adapter silences the local sequencer callback while calling `seq.panic()`, then restores the exact Live callback and clears the panel, player, effects, sessions and attacks. This assumes the pinned Live callback, which routes only to its own patch block. Preserve R101's epoch check on rendered PCM, its queued USB block check and endpoint flush. Do not write to DMA-owned storage before idle. A rejected Play cannot acquire a port. Record, held Play, stale epochs and page changes cannot rearm sound.

## First check for the owner

Start the band and sustain three more D4s on Reed. Change Voice, queue scene B, switch page and disconnect APC session 17 at block 3, frame 144. Expect playback, guest and PC D4s with three sampled attacks still present. Reconnect as 49 on the same simulated index. Stale packets cannot cut the new D4. Verify 55/55 fresh lamp packets. The pending scene applies at frame 96,000. Repeat with guest and PC, then force a lost release by filling each source quota.

For Shift + Stop, stall the output at each of 48 offsets with two occupied banks, 128 input packets and 64 staged events. Even a dropped Stop must clamp immediately. Expect zero sequencer voices, scheduled edges, pending scenes, gates and active samples. A fresh Play after idle primes 48 zero frames. [stress.inc](stress.inc) includes the modeled six-block digital queue. The original R101 eight-bar replay remains byte-identical in its test report, stereo CRC32 `2e57a821` and mono `e9038ef5`.

**Firmware check.** With the local SDK and USB source cache, `make link` builds the R101 safe profile twice offline. Both passed its release checker. The patch kept static SRAM at 237,824 bytes and reduced flash by 624 bytes. `make check` also compares six full scores against WebAssembly. `make browser` checks the muted offline page. The local lab serves the same page at `http://127.0.0.1:8109/r100/`.

**Limit.** These are memory-backed USB, lamp and DMA tests with real controller, sequencer, patch and player code. No panel timing, physical lamps, emitted audio, hardware DMA, USB delivery, runtime SRAM headroom or pin behavior is inferred. Previously mixed tails and stock synthesized percussion one-shots may decay on ordinary unplug. Panic clears them.
