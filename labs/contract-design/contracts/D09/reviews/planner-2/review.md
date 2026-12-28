# D09 planner review 2

**Approve.** All three first-pass handoffs trace to 6b5562dc668f1c1e05f168b892adfef2ac729f5a. The refined header compares byte for byte equal. The guide and acceptance coverage now distinguish deferral from idle dispatch. No new fields, variants or planner exceptions. Stock Lua remains offline.

## 1. Independent extension

The [probe](client.cpp) gives two private resumable providers different latest starts on one D06 core. With 1000 cycles per block and 100 set aside for service and margin, slot A costs 150 and slot B costs 100. At 751 elapsed cycles A deferred even though B would fit. At 750 the next block dispatched A. B ran at 800. Freezing A left its next dispatch idle, then B ran again. Counts stayed at one and two. Both providers transferred back after scheduled references retired. This tests recovery from deferral and retention of a frozen continuation using public calls only.

## 2. Remove the examples

Isolated translation unit and executable passed on GCC 12.2 x86-64. D04R and D06 plus D03R, D02 and D01 close the header dependencies. D05 and D08 remain external to this binding. Run from repository root with this review checked out.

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
extract 921ae0ce9ee519f2e130042d43241aa90c8d2fc8 D04R/final
extract bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0 D06/final
extract 59c9ca19f1e3f182049b8348ccb2602bc49b82b3 D09/v2
flags="-std=c++17 -Wall -Wextra -Werror -O2 -I$t"
echo '#include "D09/v2/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
for mode in '' -fsanitize=undefined; do
  c++ $flags $mode "$p/D09/reviews/planner-2/client.cpp" -o "$t/test"
  UBSAN_OPTIONS=halt_on_error=1 "$t/test"
done
```

Expected and observed in each mode with exit zero

```text
runs=1,2 task=16 entry=24
```

## 3. Coverage

Executed I11/M72 task dispatch and E02 scheduling with synthetic elapsed readings fixed within each block. By inspection, M85 offline authoring can omit runtime turns. D05 completions must progress independently. M38 owns D08 edit application and the owner must match receipts before wake. Preserve the last applied state and independent Panic path. Tracks sustained voices and Rhythm flips and choke across frame 31→0 must survive script delays. V08 owns full replay.

The test supplies no interpreter or physical expiry evidence. Count hooks cannot bound native calls or GC. Require V06 evidence of bounded safe points or private native context preservation, including stack growth, allocator isolation, interrupt masking and independent recovery from a stuck call. Reject live admission without that proof.

## 4. Planner uniformity

One preparation function rejects build 4 against profile 3 for both bindings. It uses the same inclusive D04R service cost in D06 and deducts 25 once for synthetic reserve. Providers received 125 and 75. With one allowed deferral, zero transport delay and a completion block, two entries rejected 127 frames and accepted 128. A reduced one-entry list accepted 96. This last check is offline arithmetic only. Replan while stopped, retain stable task and provider addresses through quiescence and recheck all remaining service deadlines.

## 5. Unused cost

Omission removes the 16-byte task and 24-byte entry per binding on this host. Freezing retains both and consumes a turn without resuming the provider. D06 does no search for a replacement. The task stores only owner, cutoff and phase. Charge initialization, timer, save and return, private stack, heap peaks, outbox and linked helpers separately. These sizes and simulated start thresholds establish no device timing.
