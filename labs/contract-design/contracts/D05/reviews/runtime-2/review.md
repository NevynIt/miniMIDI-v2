# D05 runtime pass 2 — approve

No material issue remains. I followed 52 predecessor commits. All three first reviews trace to cd6695bd5fdf3266b896024ea1c1b88b0fd01eab. Only header comments changed. They now distinguish one duplex session from separate audio tracks and require stopped construction or verified static startup.

## 1. Independent extension — pass

The new probe uses a signed delta batch and a detachable touch input paired with calibrated output. A backward move failed without spending the reserved lift position. Touch and lift retained order at frame 31. The next axis event returned busy. Clearing TX preserved both RX edges. Detach and reattach rejected the old handle and produced empty windows. These operations exercised public APIs only.

## 2. Remove the examples — pass

The direct object includes D05 with D01 and D04R alone. The duplex variant explicitly includes D02 as directed. The isolated build needed no driver, example or scheduler. I also ran my unchanged pinned first probe against v2.

## 3. Coverage — pass within scope

* Executed control H04–06,30–34,41–44,51,54–55 family operations on representative delta, contact and voltage records. Tested communication session lifetime through D02. MIDI and raw byte behavior remain inspection findings from the pinned v1 matrix and v2 responses. Preserve 51-event release capacity and independent persistent byte queues.
* Executed a padded mono pixel output and a native PCM storage range through the first probe. One start covered 2048 bytes. A short completion published no prefix, held capacity until collection and allowed retry. An obsolete echo failed stale. The last sample was 1023. This tests descriptor semantics only.
* Audio H13–20 by inspection of D01 and D05. Separate capture and playback tracks need producer readiness, common epoch, channel grouping and lead. A storage completion cannot retire a D01 reservation. HAL owns physical adaptation and pacing.
* P21/P24 need staging and deadline admission. For Tracks and Rhythm keep declared absence, missed cutoff and busy distinct. Drain late results without replay. Retain V08 checks for flips, independent chords, stale releases and timed controls.

## 4. Planner uniformity — pass

The same static storage check admits a single batch at 32 bytes, refuses the duplex endpoint there and admits it at 80. The range rerun separately checks both transfer directions against payload-only and expanded budgets. These are partial admission checks. Include ticket copies, alignment, stack, helpers, bank and DMA reach, simultaneous channels, lead and return service. Resolve one session per batch. End views and reconcile held controls before detach.

One serialized owner submits and starts each range with one slot probe apiece. Indexed completion and collection need no progress loop. Charge synchronization, bus contention, IRQ and service separately from device latency. Confirm quiescence even on failure. Keep playback code and active data in internal SRAM.

## 5. Unused cost — pass

Arm GCC 12.2.1 M0+ -Os objects exclude main. The enabled build retains the direct batch for comparison.

| Build | text | data | BSS | push body |
|---|---:|---:|---:|---:|
| Direct delta | 76 | 0 | 28 | 68 |
| Add duplex binding | 188 | 4 | 96 | 68 |

The extra 68 BSS bytes are the endpoint. Resolve occupies 56 bytes. The enabled object also emits a 40-byte static initializer and references memset. Apply the startup check to global endpoints too. Neither build emits a range pool. Direct append checks and stores one record without a session lookup. Budget detach resets outside the sample path. Object sizes exclude linked helper work and establish no timing bound.

## Local reproduction

From repository root, host GCC 12.2.0. Expected and observed zero exits and these lines in order

```text
rx=2 y=65535 tx=-1250 generation=2 sizes=28/68
tile=128 bytes=2048 last=1023 lane=56 ticket=16
```

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D05/reviews/runtime-2/client.cpp
for pair in D01:1849d20afadfa6b5a44754b4488567036c44d024 D04R:921ae0ce9ee519f2e130042d43241aa90c8d2fc8 D02:29dfd601b3bfb0fe36403539b1da50f6165921b1; do
  d=${pair%:*}/final
  mkdir -p "$t/$d"
  git show "${pair#*:}:$c/$d/contract.hpp" > "$t/$d/contract.hpp"
done
mkdir -p "$t/D05/v2"
git show 1dabf903d4132f841c0411a51803c077ef91de99:$c/D05/v2/contract.hpp > "$t/D05/v2/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t"
c++ $flags -DDUPLEX "$src" -o "$t/client" && "$t/client"
git show a7dd7bb026bcdae60b060b397d7624f936b2baf3:$c/D05/reviews/runtime-1/client.cpp > "$t/first.cpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$t/D05/v2" -DRANGE "$t/first.cpp" -o "$t/first" && "$t/first"
for mode in direct duplex; do
  opt=
  if [ "$mode" = duplex ]; then opt=-DDUPLEX; fi
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $opt -c "$src" -o "$t/$mode.o"
  arm-none-eabi-size "$t/$mode.o"
  arm-none-eabi-nm -SC "$t/$mode.o"
done
```

Repeat tie, reconnect and transfer recovery checks on PC/WASM, Pi, mobile and RP2040/RP2350. No hardware throughput, timing or concurrency qualification.
