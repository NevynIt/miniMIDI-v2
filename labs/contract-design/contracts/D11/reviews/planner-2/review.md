# D11 planner review 2

**Approve.** All three first-pass handoffs trace to 4f05f1b1215c4e3c31000aebc07eca3379001ed7. The refined header compares byte for byte equal. The guide now explicitly rechecks both cores and requires evidence for the changed selection. No new fields, variants or target work.

## 1. Independent extension

The [probe](client.cpp) moves a third service between two owners with different deferral and transport allowances. It starts with both deadlines exactly met. Moving to core 1 fails deadline 1 for stationary job 1. Rebalancing both leads passes structural checks but the previous evidence fails stale. Fresh synthetic evidence permits replay. Moving back with the revised leads fails deadline 0 for stationary job 0. Restoring the complete initial snapshot recovers replay. This also verifies that zero is a valid diagnostic index. Capture the source revision with the report before highlighting either job.

## 2. Remove the examples

The isolated header and executable passed on GCC 12.2 x86-64 using the two direct dependencies D10 and D06 and their shared D03R, D02 and D01 chain. From repository root with this review checked out run

```sh
set -e
t=$(mktemp -d)
p=labs/contract-design/contracts
extract() {
  mkdir -p "$t/$2"
  git show "$1:$p/$2/contract.hpp" >"$t/$2/contract.hpp"
}
extract 1849d20afadfa6b5a44754b4488567036c44d024 D01/final
extract 29dfd601b3bfb0fe36403539b1da50f6165921b1 D02/final
extract cdcf44caa919773c02e4480f445d1b9b5e8014ed D03R/final
extract bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0 D06/final
extract 9f8c4f2eeaf93f0e761728ff3ca1c42e88dbed42 D10/final
extract a72e829a8ef26c719d940765f3e17f01019c9892 D11/v2
flags="-std=c++17 -Wall -Wextra -Werror -O2 -I$t"
echo '#include "D11/v2/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
for mode in '' -fsanitize=undefined; do
  c++ $flags $mode "$p/D11/reviews/planner-2/client.cpp" -o "$t/test"
  UBSAN_OPTIONS=halt_on_error=1 "$t/test"
done
```

Expected and observed per mode, exit zero

```text
restored=replay jobs=96 deadlines=32 node=144
```

## 3. Coverage

Executed M87 projected admission and M88 diagnostic indices. By inspection, M85 must normalize aliases, aggregate peaks and establish memory and port closure. M86 verifies actual D10 bytes, placement and activation groups. Bind real D06 tables, D07 readiness and D08 allowed routes independently. The synthetic identities exercise equality only. No registry, physical calibration, emulator or deployment was tested.

Tracks sustained voices require release headroom. Rhythm flips and choke need pinned assets through frame 31→0. Keep unrestricted source and opaque bytes. Restricted adapters must enumerate unsupported, approximated and discarded features before consent for a separate output. Any edit invalidates consent. V08 round-trip and playback remain open.

## 4. Planner uniformity

One assessment handles 48 and 24 MHz cores at 48 kHz. A 200-cycle turn fits either 400 or 250 reserved cycles. There is no block job in this service-only fixture. With zero deferrals and five extra frames, core 0 needs 101 frames with two turns and 69 with one. With two deferrals and one extra frame, core 1 needs 129 with one and 161 with two. The receiving core fails despite adequate CPU reserve. Include all scheduled turns and prove actual progress separately. Keep borrowed tables immutable during each call and revalidate the whole deployment before publication.

## 5. Unused cost

The 144-byte host node borrows 96 bytes of jobs and 32 bytes of deadlines here. Two deadlines scan three jobs each on success. Omitting deadlines removes those six visits and row storage when no lead is required. A shared 2048-byte code claim and three 64-byte private cells fill the 2240-byte bank. Moving a service changes timing without changing allocation. No cached rotation count or playback scan is needed. Host sizes exclude actual target scheduling and service costs.
