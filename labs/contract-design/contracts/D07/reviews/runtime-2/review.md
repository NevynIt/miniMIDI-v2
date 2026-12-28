# D07 runtime pass 2 — approve

No material issues remain. I traced 70 predecessor commits. All first reviews pin ae7a3ed50ec607959cc82c22af24f11f44cc2805. The header diff only clarifies logical credit and borrow lifetime. The updated guide correctly checks reachable priming thresholds and the shortest refill interval.

## 1. Independent extension — pass

A repeating five-byte quantum rejected a 19-byte extent. A fresh 20-byte binding loaded pages of 15 and five bytes at offsets 11 and 26. The probe read the last element of each quantum through separate front calls. After consuming the first page, refill wrapped to offset 11 while the second page remained readable. Closing during refill removed access immediately but left pending true and done false. Exact completion after close retired the operation without publishing the new bytes. Duplicate completion returned stale. A stale expected revision also failed without replacing the active image. Publishing with the correct expected pointer succeeded.

## 2. Remove the examples — pass

The isolated tree contained D07 v2, D05, D04R and D01 headers only. D06 supplies scheduling context separately. The revised comments now state beside front that a borrow covers exactly Width elements and expires before any mutating owner call. No consumer support, scheduler or driver was needed. Only external writes were simulated.

## 3. Coverage — pass within scope

Executed source, retirement and revision switching. The pinned first probe also passed sink credit recovery, early drain, short completion and stopped retry. By inspection of the pinned evidence matrix and responses

* P11/P12 sequential assets compose with pinned generations. Preload random zones. P17/L07 own conversion and tail validity. P21 fills recording windows. P24 combines D06 service with D05 retirement.
* L05–08 own stable identities, inactive writes, validation, synchronization and recovery. A pointer switch gives serialized visibility only. Retain old objects through last use and prevent identity reuse while observed.
* Tracks and Rhythm require timely flips, explicit cuts on missing replacements and no replay after cutoff. Preserve independent sustained voices, stale releases, choke and repeated flips in V08.

## 4. Planner uniformity — pass

Apply byte alignment, object bounds, SRAM and worst service delay checks to both directions. The new source primed four of six nominal quanta. Reject a threshold of five and a two-quantum refill delay because only one quantum remains at the first page release. The other probe's recording credit returned to two with one partial quantum already written. Validate all phases and finite tails.

At 48 kHz mono/stereo PCM16 require 96000/192000 bytes per second per direction. A 40 ms stall plus four guard blocks consumes 64 blocks. Full 2 KiB pages give 32/16 blocks, requiring at least three/five pages respectively for that isolated delay. Require sustained throughput separately, including competing saves and D06 deferral. R279 mixed losses justify refusing unsupported combinations. SPI evidence does not qualify native four-bit GPIO, PIO or DMA timing.

## 5. Unused cost — pass

Recompiled my first probe with Arm GCC 12.2.1 M0+ -Os against v2. Advance-only objects retained 98 text bytes for source and 252 with sink enabled. The source body stayed 90 bytes and the optional sink body added 146. No data or BSS in those objects because instances are external. Actual host windows in that probe each used 200 bytes for 24 payload bytes. Budget per-page lanes, alignment, tickets, helpers and stack separately.

No automatic revision work or device calls in advance. Sink sealing charges wide arithmetic on page transitions. One start and finish per range include D05 submission, dispatch, posting and collection. R269's per-cell turns are unnecessary. Keep playback code and active pages in internal SRAM. Serialize owners, synchronize handoffs, account for IRQ and bus interference and confirm quiescence even on failure. No PB waiting.

## Local reproduction

From repository root, GCC 12.2.0 host. Expected and observed exit zero for both probes with

```text
primed=4 closed=1 ready=0 revision=2
last=9 retry=17 sizes=200/200
```

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D07/reviews/runtime-2/client.cpp
for pair in D01:1849d20afadfa6b5a44754b4488567036c44d024 D04R:921ae0ce9ee519f2e130042d43241aa90c8d2fc8 D05:1bc8258189cd4e65068630f8813f5276ddeab685; do
  d=${pair%:*}/final
  mkdir -p "$t/$d"
  git show "${pair#*:}:$c/$d/contract.hpp" > "$t/$d/contract.hpp"
done
mkdir -p "$t/D07/v2"
git show c8c33cc40eaa15ea1b3ab89dc3b68b2c3686bdb0:$c/D07/v2/contract.hpp > "$t/D07/v2/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D07/v2"
c++ $flags "$src" -o "$t/client" && "$t/client"
git show a9c795158e11788e68d697cf3765ef0a34c62714:$c/D07/reviews/runtime-1/client.cpp > "$t/first.cpp"
c++ $flags "$t/first.cpp" -o "$t/first" && "$t/first"
for mode in in both; do
  opt=
  if [ "$mode" = both ]; then opt=-DSINK; fi
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $opt -c "$t/first.cpp" -o "$t/$mode.o"
  arm-none-eabi-size "$t/$mode.o"
  arm-none-eabi-nm -SC "$t/$mode.o"
done
```

Repeat close, wrap, credit and recovery checks on PC/WASM, Pi, mobile and RP2040/RP2350. Hardware timing, concurrent transfers and durability remain unqualified.
