# D07 planner pass 1 — approve

One serialized Window supports both directions with independent page geometry. The ownership and admission rules are sufficient for the tested cases. No material gap found. Two small documentation changes would reduce the risk of overestimating available space.

## 1. Independent extension

I connected a looping source with four three-byte quanta per page to a sink with two per page. This tests unequal producer and consumer boundaries under overlapping reservations. A 14-byte slice failed setup. The corrected 15-byte slice at offset 9 dispatched 12 then 3 bytes. With both pages occupied the source returned idle. After four advances only one quantum remained while the next request wrapped to 9.

The sink filled while its first write was outstanding. A further advance failed without losing data. Retiring six bytes restored two writable quanta. I sealed a three-byte tail during the second write, verified the final offset 36 and byte 93, and checked that done stayed false until the tail retired. Closing the source during refill kept it pending until completion and suppressed further publication. These are owner transitions with synthetic external data, no autonomous device execution.

## 2. Remove the examples

An isolated include and the probe compiled against D05, D04R and D01 only. D06-final bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0 is schedule evidence, outside the header dependency chain. No application, file parser or driver needed.

Minor edit beside ready and front — explicitly say that ready counts logical quanta across pages while front exposes exactly Width elements. Adjacent pages contain lane metadata between payloads. Reading ready × Width elements from one pointer would overrun the first array. State the README rule that every borrow ends before any mutating owner call. Both recording and prefetch benefit without changing layout or adding checks.

## 3. Coverage

The pinned analysis matrix and acceptance replay provide the inspection evidence below. I executed the window checks above only.

* P11–13 M49,56–59 and P24 M77 compose sequential staging with pinned resident zones. Preload random-access tables. P17 M65 owns conversion, rate changes and filter history. P01–10 and P14–16 retain event, voice and DSP ownership.
* P21 M78–79 uses private writable pages and gated publication. L05–08 own object identity, validation, flush and recovery. Revision switches a validated pointer at a serialized boundary. A stopped or interrupted take must leave the previous generation visible. Neither done nor pointer replacement proves durability. R264 and R273 remain relevant failure cases.
* Surface and script clients request prepared work. Engine, HAL and tools own D06 service, physical resources and qualification. D05 completion requires visibility and quiescence. R269's 19 turns are fixture-specific. Confirm pin availability, PIO/DMA, bus conflicts and latency separately for SPI and native four-bit SD. External staging still needs an admitted internal SRAM path.
* Tracks and Rhythm require enough reserve for simultaneous scene bursts while old readers remain pinned. Four 2 KiB flips need 8192 payload bytes plus old generations and transfer state. Preserve absent cuts, late drain without replay, independent Tracks polyphony, choke and stale releases. V08 retains 31/32 timing, repeated R200 flips, sustained B and compensated remote lead.

## 4. Planner uniformity

The same compile-time memory and maximum-transfer check accepted both shapes at 12 bytes and only the sink at six. Actual admission must additionally check the backing extent, every offset and short count, alignment, adapter access, fair arbitration and service deadlines. A three-byte tail may need explicitly costed staging on sector devices. No provider switch is necessary.

Minor edit to the watermarks paragraph — give a numerical short-loop case. My nominal capacity was eight but priming stopped at five. The weakest refill edge had one remaining quantum instead of four. A threshold of six could never arm. Check the reachable initial count and minimum across wrap phases offline. This also applies to finite tails. No extra window field is needed.

At 48 kHz mono PCM16 consumes 96000 B/s and stereo 192000 B/s. Stereo duplex needs 384000 B/s before overhead, already above the draft's R140 loaded read figure of 333102 B/s. One full 2 KiB reserve lasts 21.33 ms mono or 10.67 ms stereo. A 40 ms stall plus four guard blocks needs 64 spare blocks, at least three mono or five stereo pages under full-page assumptions. Repeated delays also require a sustained deficit bound. Budget dispatch and collection separately, including D06 rotations and deferrals. Preload, explicitly degrade or refuse unproved profiles. Keep concurrent saves out of the default budget.

## 5. Unused cost

GCC 12.2.0 x86-64 measured 2152 bytes for one mono page and 4264 for two. The additional 2112 bytes include 2048 payload and 64 metadata/alignment. One active ticket measured 16 bytes. The separate Revision pointer measured eight bytes and is absent from Window. The probe's small source and sink cost 200 and 184 bytes, making descriptor overhead significant for tiny pages. Prefer resident D01 storage for short loops. Keep one lane per page where direct asynchronous access avoids payload copies. One start and one finish per transfer, no per-cell polling. Account for synchronized handoffs, helper placement and stack separately.

## Local verification

From this review directory with Debian GCC 12.2.0. The draft has no publication page. Local verification covers the committed review bundle and builds.

~~~sh
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D04R/final" "$tmp/D05/final" "$tmp/D07/v1"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 921ae0ce9ee519f2e130042d43241aa90c8d2fc8:$root/D04R/final/contract.hpp > "$tmp/D04R/final/contract.hpp"
git show 1bc8258189cd4e65068630f8813f5276ddeab685:$root/D05/final/contract.hpp > "$tmp/D05/final/contract.hpp"
git show ae7a3ed50ec607959cc82c22af24f11f44cc2805:$root/D07/v1/contract.hpp > "$tmp/D07/v1/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$tmp"
echo '#include "D07/v1/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags client.cpp -o "$tmp/client" && "$tmp/client"
c++ $flags -O2 -fsanitize=undefined -fno-sanitize-recover=all client.cpp -o "$tmp/checked" && "$tmp/checked"
~~~

Expected and observed silent include success and two zero exits with this trace.

~~~text
tail=3 mono=2152 double=4264 ticket=16
primed=5 nominal=8 wrapped=9 source=200 sink=184 revision=8
~~~

Repeat on desktop, WASM, Pi, mobile and both Pico families as applicable. Host probes establish no physical throughput, concurrency or persistence guarantee.
