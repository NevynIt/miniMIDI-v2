# D03 runtime pass 2 — approve

No material issues remain. The two first reviews pinned by v2/handoff.json trace to draft 0b3c2bcbce21f22eaf976d13cffb15686d3ae8d3 and its approved D01 and D02 inputs below.

## Recovery verified independently

I ran the client before inspecting the example and responses. After 1285 full windows of unmatched strikes, attack 65536 at offset 7 faulted after seven samples. The exclusive PCM destination contained 4096 at frame 6. Owner discard before advance left zero at the delayed tap. RR reported stopped. After stop and fresh preparation the next block stayed silent until frame 7, then sounded at 8192. A rejected velocity ceiling also left a destination requiring cleanup. MIDI discard reset its count and preserved the separate input.

This resolves the partial-write concern without copying every successful output. Charge 64 bytes cleared per failed PCM destination or one count reset per MIDI destination. Do this before publication, transfer or advancement using valid owner bindings. Suppression must cover history too. Neither action releases outstanding notes. Preserve originals in separate storage unless this is the last use. Quiesce before stop and keep retired assets inaccessible to reset and destruction.

## Cost and response

* The revised slot ceiling holds. For N voices and E events, outer scans cost at most (E+32)N visits. Initial occupants plus attacks bound thefts and completions. Initial pedal holds plus offs bound tail entries. Together these add at most (2N+E)N rank visits. At three voices and 51 events this gives 420 visits. Include transition logic, samples, saturation and calls separately. Deferring the newest-rank branch until V02 is reasonable given the unchanged bound.
* Minor wording correction for TIMING.md. In detail::timeline the inner frame < offset test fails once per event, up to 51 times even with all offsets zero. It succeeds at most 31 times in total. The final fill completes 32 frames. Keep offsets for ordered cuts and automation. Dropping them saves no D01 allocation cell at capacity 51.
* M0+ GCC 12.2.1 -Os emitted 144 bytes for Manager::run, 368 for event and 60 for remove. With constexpr tuning no double helper was unresolved. The object still references memcpy, memset, unwind support and printf. Audit the linked playback closure separately from test printing. Place active code, tables, clips, stack and state in internal SRAM. Budget reset temporaries while stopped.
* One trio entry writes 64 PCM bytes versus three solo entries and two sums writing 320 bytes in the separate comparison. Count routing, D01 clears and each D02 transform too. Bind rate, schema, arithmetic and image offline. hasRR permits one bounded step per grant. Full TX leaves a pending indicator with no guaranteed delivery time. Serialize PB, RR and lifecycle. Charge cross-core synchronization, IRQ service, bus contention and confirmed DMA retirement separately. No waits in the examined playback paths.

## Reproduction

From repository root, GCC 12.2.0 host with standard headers.

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
h=920eb177d50a33d562777ef9ecd171c3bf7ea913
src=$c/D03/reviews/runtime-2/client.cpp
mkdir -p "$t/D01/final" "$t/D02/final" "$t/D03/v2"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$c/D01/final/contract.hpp > "$t/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$c/D02/final/contract.hpp > "$t/D02/final/contract.hpp"
git show "$h:$c/D03/v2/contract.hpp" > "$t/D03/v2/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$t/D03/v2" "$src" -o "$t/client" && "$t/client"
arm-none-eabi-g++ -mcpu=cortex-m0plus -mthumb -Os -std=c++17 -I"$t/D03/v2" -c "$src" -o "$t/p.o"
arm-none-eabi-nm -SC "$t/p.o"
git show "$h:$c/D03/v2/examples.cpp" > "$t/D03/v2/examples.cpp"
(cd "$t/D03/v2" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
```

Both host exits were zero. Client then example printed

```text
fault=4 prefix=4096 history=0
restart=0/8192
solo 4096 stolen 2048 pedal 2048 tail 1024 end 0
trio 6144 velocity 63
matched 32 frames; mono 288 trio 312 table 320 bytes
Tracks retrigger 1100 flip 2100 CC 1100 missing 100 choke 2100 bus 3622
Rhythm retrigger 1100 flip 2100 CC 1100 missing 100 choke 2100 bus 3622
fault frame 30 3232 delayed 0 MIDI 0
lamp 1 fixed half 0 float half -1
```

Repeat fault isolation, steals and rounding across desktop, WASM, Pi, mobile and RP2040/RP2350. Tracks and Rhythm exercise synthetic timing and a rendered chord. Keep sustained independent polyphony, repeated R200 flips, missing hits, stale releases, choke and automation in V08. Host execution and object inspection only. Physical timing and concurrency remain unqualified.
