# D07 planner pass 2 — approve

All three first-pass handoffs trace to ae7a3ed50ec607959cc82c22af24f11f44cc2805. The header diff changes only the ready and front comments. The refined guide includes the five-of-eight priming case and requires checking every wrap phase. Both planner requests are resolved. No material gap found.

## 1. Independent extension

I tested an odd number of physical pages against a two-page repeating slice. An odd PCM16 byte offset failed setup. At offset 4 the valid slice dispatched 12, 4, 12 and 4 bytes at offsets 4, 16, 4 and 16. All three pages were initially occupied at seven readable quanta. After consuming the first three and refilling with a short page, all were occupied at five. The probe checked the next two page markers through separate borrows. It closed cleanly. A separate recorder sealed four bytes and retired with only three transferred. It reported failure, no live request and no successful termination. The first-pass rerun independently verified successful partial drain and recovery from exhausted credit.

## 2. Remove the examples

An isolated include and both clients used the three pinned headers below plus standard C++ headers. D06-final bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0 supplies scheduling evidence without a mandatory scheduler import. No consumer support, file parser or driver entered the build. The header now states that logical readiness spans pages while each pointer covers only Width elements and expires before owner mutation.

## 3. Coverage

The pinned draft matrix, refinement responses and guide support these mappings by inspection. My executions cover sequential source and sink behavior only.

* P11–13 M49,56–59 and P24 M77 compose prefetch and pinned assets. Preload random-access zones. P17 M65 owns conversion, filter history and tail interpretation. Other processing jobs retain independent event and DSP state.
* P21 M78–79 uses private recording pages. L05–08 own generation identity, validation, synchronization and recovery. Reject a short write before publication. Revision switches a validated pointer under serialization. Neither that switch nor done proves durability.
* D05 handles synchronized retirement and D06 supplies service opportunities. Engine and tools must validate resources and contention. Keep external PSRAM and flash staging outside baseline PB. SPI results cannot qualify native four-bit SD wiring or throughput.
* Tracks and Rhythm require burst capacity before scene activation and old generations pinned through the last reader. A missing flip cuts the lane. Drain late candidates without replay. V08 retains independent Tracks chords, sustained B, repeated flips, choke, stale releases, 31/32 timing and compensated remote lead.

## 4. Planner uniformity

One constexpr storage and transfer predicate admitted both shapes at 12 bytes and only the recorder at eight. Check actual slice extent, every short request, hardware alignment, workspace and supported service latency separately. The new loop's full occupancies alternate 3+1+3 and 1+3+1. Six is an achievable initial threshold but an impossible refill target in the second phase. The weakest release leaves four quanta. Reject a five-quantum delay despite nominal capacity nine. This is an offline calculation with no extra runtime field.

At 48 kHz mono PCM16 needs 96000 B/s and stereo 192000 B/s. A 40 ms stall plus four guard blocks needs 64 blocks of slack. With full 2 KiB pages that means at least three mono or five stereo pages for that isolated stall. Prove cumulative throughput and fair arbitration separately. Include dispatch and collection opportunities, DMA, IRQ, bus interference and copy costs. Concurrent saves require their own evidence. R269's prototype turn count gives no service guarantee.

## 5. Unused cost

On x86-64 the small source and sink measured 280 and 184 bytes. The earlier probe reproduced 2152 bytes for one 2 KiB mono page and 4264 for two. The incremental 2112 includes 64 bytes beyond payload. Tickets measured 16 bytes each. The independent eight-byte Revision object is optional. No extra storage or branches result from the clarification. Prefer resident D01 data for tiny loops. Price one start and finish per transfer and one outstanding request per window.

## Local verification

From this review directory with Debian GCC 12.2.0. This stage has no publication page. The local check covers the committed review bundle and builds.

~~~sh
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D04R/final" "$tmp/D05/final" "$tmp/D07/v2"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 921ae0ce9ee519f2e130042d43241aa90c8d2fc8:$root/D04R/final/contract.hpp > "$tmp/D04R/final/contract.hpp"
git show 1bc8258189cd4e65068630f8813f5276ddeab685:$root/D05/final/contract.hpp > "$tmp/D05/final/contract.hpp"
git show c8c33cc40eaa15ea1b3ab89dc3b68b2c3686bdb0:$root/D07/v2/contract.hpp > "$tmp/D07/v2/contract.hpp"
git show adf282c3026a97a1ea2b32249fbe178174df88d0:$root/D07/reviews/planner-1/client.cpp | sed 's@D07/v1@D07/v2@' > "$tmp/prior.cpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$tmp"
echo '#include "D07/v2/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
for src in client.cpp "$tmp/prior.cpp"; do
  c++ $flags "$src" -o "$tmp/client" && "$tmp/client"
done
c++ $flags -O2 -fsanitize=undefined -fno-sanitize-recover=all client.cpp -o "$tmp/check" && "$tmp/check"
~~~

Expected and observed silent include success and zero exits. UBSan repeated the first line without diagnostics. The failed flag is the intended short-write rejection.

~~~text
nominal=9 primed=7 shifted=5 failed=1 source=280 sink=184
tail=3 mono=2152 double=4264 ticket=16
primed=5 nominal=8 wrapped=9 source=200 sink=184 revision=8
~~~

Repeat on desktop, WASM, Pi, mobile and both Pico families as applicable. Physical progress, contention and persistence remain unqualified.
