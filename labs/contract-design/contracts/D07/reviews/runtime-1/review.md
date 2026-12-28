# D07 runtime pass 1 — approve

No material API gap found. I followed 66 predecessor commits. D06 supplies scheduling context. The isolated executable needs D05 and its D01 and D04R dependencies only.

## 1. Independent extension — pass

A three-element PCM16 quantum exercises non-power-of-two addressing. Two pages each hold two quanta. A repeating 18-byte slice at offset 10 dispatched 12 bytes then six. Physical capacity was four quanta but only three were ready. I copied three complete quanta into a separate recorder. Its first page retired while the next was partially filled. Credit correctly returned to two quanta under the 30-byte limit. Early close drained six bytes at offset 42 and preserved the last value 9.

The source wrapped to offset 10. A previous echo failed stale without losing the live request. A ten-byte completion against twelve failed the window and exposed no front. A fresh stopped binding produced 17 and drained successfully. External writes were simulated. No substitute cursor or scheduler was needed.

## 2. Remove the examples — pass

Only pinned headers and standard includes were present. The header identifies byte offsets, element width, direction, view expiry and terminal states. The recording type uses const elements for device access while front returns a writable producer view. Keep the README rule to end each borrow before other mutation. Optional editorial improvement: put this stronger condition beside front, since close also invalidates a view.

## 3. Coverage — pass within scope

Executed source, sink, loop, partial drain and failure paths. By inspection of v1 analysis and README

* P11/P12 sample playback and kits can stage sequential ranges or preload random zones. P17/L07 own conversion and filter history. P21 directly fills recording pages. P24 composes bounded D06 service. D05 owns actual transfers and synchronization.
* L05/L06/L08 retain old objects, validate inactive candidates, synchronize and commit metadata last. Revision only switches a pointer. Prevent address reuse while observed. Interrupted saves must leave the active selection intact. No durability test here.
* Tracks and Rhythm require pinned generations, timely flips and cuts on missing replacements. Never replay a missed attack. Preserve independent sustained voices, stale releases, choke and repeated flips in V08.

## 4. Planner uniformity — pass

Both types accept single-owner arrays and use the same start/finish handshake. The recording constructor rejected repeat. Check object bounds, alignment, memory, service and worst wrap phase for either direction. My two-page loop leaves just one quantum after releasing its first page. Reject a two-quantum refill delay there or preload. A nominal full-page calculation would admit it incorrectly.

At 48 kHz mono/stereo PCM16 demand 96000/192000 bytes per second per direction. A 2048-byte batch spans 32/16 blocks. A 40 ms stall plus four guard blocks requires 64 blocks of slack, hence at least three/five full pages respectively. Repeated such delays cannot sustain either rate. Include both directions, queue residence, IRQ, bus contention and D06 deferral. R279 mixed traces in the pinned analysis justify separate save admission. R138 SPI throughput does not establish native four-bit performance. Qualify CLK, CMD, four data lines, PIO/DMA and GPIO conflicts independently.

## 5. Unused cost — pass

M0+ GCC 12.2.1 -Os objects exclude main and all storage instances.

| Advance operations | text bytes | consume | commit |
|---|---:|---:|---:|
| Source | 98 | 90 | absent |
| Source and sink | 252 | 90 | 146 |

No data or BSS in either object. Each actual host window measured 200 bytes for 24 payload bytes. Budget per-page lane metadata, padding, tickets and stack. This deliberately tiny batch is expensive per byte. Prefer qualified multi-sector batches. The probe's explicit 18-byte copy connects independent lifetimes. Direct processing can use front without that copy. Neither advance path issues device calls. Sink sealing still updates a 64-bit remaining count on page transitions.

Unlike R269's 19-turn fixture, one successful range needs one start and one finish including D05 submission, dispatch, posting and collection. Charge actual linked helpers, publication and synchronized handoffs. Keep playback code and active pages in internal SRAM. Confirm worker quiescence before finish, including failure. No PB wait. No revision object or transaction work on these paths.

## Local reproduction

From repository root, host GCC 12.2.0. Expected and observed exit zero with

```text
last=9 retry=17 sizes=200/200
```

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D07/reviews/runtime-1/client.cpp
for pair in D01:1849d20afadfa6b5a44754b4488567036c44d024 D04R:921ae0ce9ee519f2e130042d43241aa90c8d2fc8 D05:1bc8258189cd4e65068630f8813f5276ddeab685; do
  d=${pair%:*}/final
  mkdir -p "$t/$d"
  git show "${pair#*:}:$c/$d/contract.hpp" > "$t/$d/contract.hpp"
done
mkdir -p "$t/D07/v1"
git show ae7a3ed50ec607959cc82c22af24f11f44cc2805:$c/D07/v1/contract.hpp > "$t/D07/v1/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D07/v1"
c++ $flags "$src" -o "$t/client" && "$t/client"
for mode in in both; do
  opt=
  if [ "$mode" = both ]; then opt=-DSINK; fi
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $opt -c "$src" -o "$t/$mode.o"
  arm-none-eabi-size "$t/$mode.o"
  arm-none-eabi-nm -SC "$t/$mode.o"
done
```

Repeat wrap, credit, short transfer and recovery on PC/WASM, Pi, mobile and RP2040/RP2350. Hardware timing, concurrent transfers and durability remain unqualified.
