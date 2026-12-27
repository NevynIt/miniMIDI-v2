# D05 runtime pass 1 — approve

No material API gap found. I followed 48 predecessor commits via the draft handoff. Keep the two pinned code dependencies and the direct paths for families that need no range queue.

## 1. Independent extension — pass

My isolated probe overlaps a padded 9×2 monochrome output with a native PCM16 input at the upper end of a 64-bit object. The last visible pixel sets byte 5 to 128 without touching padding. Column 9 fails. The lane rejects odd and overrun offsets, then dispatches one 2048-byte request ending exactly at the extent. A simulated short completion posts successfully but publishes no prefix. The unread failure holds capacity. Collection frees it. After resubmission the previous echo fails stale. One exact completion exposes the original buffer with final sample 1023. Both device edges are simulated. The fill loop represents external writes only.

## 2. Remove the examples — pass

The header alone identified units, ownership, dispatch, failure and collection. Only D01 and D04R final headers plus standard C++ headers were in the build. No example, driver or scheduler dependency. Preserve the distinction between finish acknowledging posting and poll exposing usable bytes.

## 3. Coverage — pass within scope

Executed pixel and storage paths above. Remaining coverage by inspection of v1/analysis.md, README and acceptance, including their five-family map.

* Communication (R209) composes D02 MIDI and persistent byte queues. Reserve releases before attacks and budget 51 events per window. Transport pacing and session teardown remain adapter work.
* Audio H13–20 (R219/R278) uses D01 tracks, independent directions and synchronized channel readiness. One outstanding borrow per track. A readable slot alone cannot establish epoch or wire lead.
* Controls (R210) preserve tied edges. Append checks dimensions, kind and order before mutation. Reserve release capacity and keep held state outside clear. Calibration and physical limits belong upstream.
* Pixels (R211) use fixed stride and immutable output until collection. Storage (R215/R238/R269) uses one range with separately charged physical segmentation. P21/P24 need staging and lead. Acknowledgement cannot establish durability.
* For Tracks and Rhythm keep ready, absent, late and saturated distinct. At cutoff suppress late hits and drain later without replay. Preserve flips, independent voices and timed controls in V08. Musical and transport policies stay outside the lane.

## 4. Planner uniformity — pass

One local check charges payload, lane and two tickets for both bindings. Static assertions accept budgets 2200 and 160 and reject payload-only budgets 2048 and 8. The service bound of 20 is synthetic and covers submission only. Actual plans must add alignment, request and result storage, service, staging, linked code, stack and interference. Check DMA reach, native representation, element counts, bus, core, channel and IRQ allocations per target.

One serialized owner submits and starts once per useful range, each probing one D04R slot. Finish and poll are indexed. No per-cell CPU turn or PB wait. Reserve launch space, synchronize both handoffs and confirm quiescence even on removal. Drain before address reuse. Failed bytes remain physically present and must stay inaccessible. Charge worker residence, IRQ, bus contention and publication against actual lead separately from caller response. R275's differing call and IRQ spans reinforce that distinction.

## 5. Unused cost — pass

Arm GCC 12.2.1 Cortex-M0+ -Os objects exclude main and the simulated fill.

| Object | text | data | BSS | mark body |
|---|---:|---:|---:|---:|
| Tile only | 48 | 0 | 8 | 40 |
| Add PCM input and offer | 232 | 4 | 2112 | 40 |

The second BSS is exactly 8 tile + 56 lane + 2048 payload bytes. The offer body is 116 bytes. A separate 52-byte global initializer and unresolved memset occur in the enabled object. **Minor setup clarification** for static firmware builds, verify startup runs constructors or construct lanes explicitly during stopped setup. This avoids an uninitialized binding without a per-call guard. Price actual linked helpers separately. The direct tile needs no queue, format dispatch or lane startup. Keep playback code and active data in internal SRAM.

## Local reproduction

From repository root, GCC 12.2.0 host. Expected and observed exit zero with

```text
tile=128 bytes=2048 last=1023 lane=56 ticket=16
```

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D05/reviews/runtime-1/client.cpp
mkdir -p "$t/D01/final" "$t/D04R/final" "$t/D05/v1"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$c/D01/final/contract.hpp > "$t/D01/final/contract.hpp"
git show 921ae0ce9ee519f2e130042d43241aa90c8d2fc8:$c/D04R/final/contract.hpp > "$t/D04R/final/contract.hpp"
git show cd6695bd5fdf3266b896024ea1c1b88b0fd01eab:$c/D05/v1/contract.hpp > "$t/D05/v1/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D05/v1"
c++ $flags -DRANGE "$src" -o "$t/client" && "$t/client"
for mode in direct range; do
  opt=
  if [ "$mode" = range ]; then opt=-DRANGE; fi
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $opt -c "$src" -o "$t/$mode.o"
  arm-none-eabi-size "$t/$mode.o"
  arm-none-eabi-nm -SC "$t/$mode.o"
done
```

Repeat exact, short, stale and stride checks on PC/WASM, Pi, mobile and RP2040/RP2350. No hardware throughput, concurrency or deadline qualification.
