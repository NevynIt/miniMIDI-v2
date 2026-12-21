# R99 · Give Reed a breath

Use [player.hpp](player.hpp) and [live.patch](live.patch). The patch is against APC Live `7abeff13487f`. It changes only `performance/music.hpp`. Adapt the same hooks if the session patch is already in place. Keep your own transport, panel and output safety.

Run `bash r99/test.sh` from `labs/dsp-vm`. It extracts fixed Git inputs to `build-r99/`, exercises ownership and compares 76 strengths and 19 root renders with mMedia. The patched APC Live regression runs under ASan and UBSan. No device or external sample library needed. The complete example is `build-r99/labs/apc-emulator/performance/music.hpp`.

## Bring it to Alpha

1. Put `player.hpp` beside mMedia's `mmb1.hpp` and generated `embedded.hpp` from `afd6c86643137193e262bf1ee7957ff1668a95de`. Preserve the MIT attribution. Apply `patch -p1 < /path/to/live.patch` from `labs/apc-emulator` on a clean copy of the base.
2. While muted, let R103 preload at most 65,536 bytes once. Decode into persistent descriptors outside the audio loop. On read failure pass null for SD. Example after initialising Live, where `music` is the existing `live::Music` and the optional SD bank has already been validated.

```cpp
#include "embedded.hpp"
static mmb1::Bank fallback;
void bindSounds(live::Music& music, const mmb1::Bank* sd) {
    auto ok = mmb1::decode(mmb1::embedded, sizeof mmb1::embedded, fallback);
    music.attacks.bind(sd, ok == mmb1::Error::ok ? &fallback : nullptr);
    music.richReed = true;
}
```

3. Publish changes only between blocks. Keep bank descriptors and bytes immutable through the last borrowed voice. Use `quiet()` before reusing storage. No PCM copies, allocation, file access or signals to another core inside rendering.
4. Feed key and pedal events on their actual offsets. Kit uses the original `drumSound` index, its low three bits for ID and upper bits for tuning. If `strike` succeeds skip the synthetic drum. For Reed (strip 2, sample 8) and Bell (strip 5, sample 9) always retain Live's body, key, envelope and filter. K1 shapes the body, X/Y include the attack. Set `richReed=false` for the existing simpler oscillator. For unmodified Live timbres bind two null pointers as well.
5. Associate each logical Live origin with its accepted session in `attackSession[src]`. On loss call `detachLayer(src, oldSession)` before replacing that session, including the direct origins owned by that controller. Ignore stale packets upstream and retire queued events and UI state in the session adapter. Never retire another player's sequence. The stock preview sentinel is shared, so separate simultaneous preview sessions upstream if needed. The bare player accepts `detach({source, session})`. Live's `quiet()` calls `attacks.panic()`. Keep R97's independent output latch and flush for actual Panic.

## Per sample

```cpp
r99::Player attacks;
attacks.bind(sd, flash);             // decoded, long-lived banks
int dry[8]{};
attacks.strike({0, 7}, 2, 8, 62, 96, 0, 3);  // source 0, session 7, D4, parent slot 3
attacks.mix<2>(dry);                 // one frame, after events, before strip processing
```

Live's 16 melodic slots are the only key allocator. Cancel the previous sample on parent reuse, including steals by a synth-only voice. Call `release(slot)` at actual release after pedal handling. It fades over 64 frames. Drum hits run to completion. The four concurrent attacks prefer free slots, releasing tails, then oldest. Drums steal drum hits first among sustained attacks. Stealing cuts just the transient immediately. The parent stays playable. Inspect `active()`, `steals`, `hits[1]` (flash), `hits[2]` (SD) and `voice(i)` for i in 0…3. Counters survive Panic.

**SD witness.** With a fresh player bind only the validated SD bank (64,648 bytes, whole CRC32 `bf5ab681`). Strike `{0,7},5,9,72,127` once. For 11,136 frames zero the dry array, call unity `mix(dry)` and collect dry[5] as PCM16LE. Expect `4ba09cca`, with even samples alone `02e54042`. The stage mix uses one quarter gain before effects. Flash lacks ID 9, so the same isolated strike must return false. See [all vectors](results/checks.csv). These are offline checks. The panel operator still measures actual card origin, USB load, stack and worst full 48-frame deadline.

**Link cost.** `bash r99/firmware.sh` links the same WeAct APC Live application and USB disk twice, using the existing SDK and APC's pinned USB dependency cache. Build only. The sample version reserves a full 65,536-byte empty SD arena and two bank descriptors. [GNU Arm size](results/arm.csv) increases by 66,000 B static SRAM in total (464 B beyond the arena) and 19,624 B in flash including 16,252 B of embedded hits and Reed. Final peak stack, driver usage and timing depend on the integrated deployment.
