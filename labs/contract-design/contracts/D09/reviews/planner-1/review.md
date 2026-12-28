# D09 planner review 1

**Approve for offline use and conditional admission.** No live Lua backend qualifies on this evidence. Keep scripts out of the playback chain. One documentation clarification follows from the rotation test below.

## 1. Independent extension

[Client](client.cpp) binds two synthetic providers through the actual D06 Core. A waiting continuation and a faulting provider share one preparation function. The first saw 120 cycles, refused armed disposal and froze while waiting. The second saw 220, faulted once and remained failed. After scheduled references expired, a simulated matched completion enabled one wake, offline completion with zero allowance and one transfer of ownership. The owner must correlate and copy the reply before wake. The test exercises the state transition only. Its constant clock models dispatch without elapsed-time evidence.

## 2. Remove the examples

The isolated translation unit and executable need only D04R and D06 with the latter's D03R, D02 and D01 chain. D05 and D08 remain composition dependencies. No interpreter, examples or platform headers were needed. From the repository root with this review checked out run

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
extract 6b5562dc668f1c1e05f168b892adfef2ac729f5a D09/v1
flags="-std=c++17 -Wall -Wextra -Werror -O2 -I$t"
echo '#include "D09/v1/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
for mode in '' -fsanitize=undefined; do
  c++ $flags $mode "$p/D09/reviews/planner-1/client.cpp" -o "$t/test"
  UBSAN_OPTIONS=halt_on_error=1 "$t/test"
done
```

Expected and observed per mode on GCC 12.2 x86-64, exit zero

```text
tasks=32 entries=48 providers=8 frozen=idle
```

## 3. Coverage

Executed I11/M72 ownership and E02 turn integration with synthetic inputs. By inspection of the guide and analysis, T01/M85 can prepare automation offline. M38/D08 owns actual edit visibility. Keep the last applied state through late results or script failure. D05 tickets must progress independently and retire before disposal. Keep Panic and recovery native. Tracks sustained voices and Rhythm choke or flip decisions across frame 31→0 stay with prepared playback. V08 must replay these cases. No format switch belongs here.

R261 count hooks cannot bound a native binding, allocation or GC pause. A constrained interpreter needs a worst-case interval between safe points. Native suspension needs independent supervision, bounded masked time and complete register and private stack preservation including any floating-point context. Reject shared indispensable locks across either suspension. V06 still needs expiry, stack, teardown and playback evidence. This review establishes no Lua or MCU timing.

## 4. Planner uniformity

One typed D04R service bound per concrete rr entry. Both providers rejected a mismatched build and a reserve consuming the entire grant. Pass the same inclusive cost to D06. The 200 and 300 cycle fixtures with 80 reserved each failed group preparation at RR capacity 299 and passed at 300. Reject unqualified builds before arm. Keep immutable tables, tasks and private providers stable until all scheduled and asynchronous references retire.

**Clarify acceptance section 3, expiry row.** A deferred turn preserves the D06 cursor. A dispatched frozen slot preserves provider state and advances the D06 cursor. The probe observed idle at slot zero on block two and slot one on block three. With zero deferrals and transport delay, List::fitsLead accepted 64 frames for one entry and rejected it for two. Count all scheduled slots when checking other services, including frozen or waiting scripts. Recheck lead after any stopped plan change. This wording correction requires no API change.

## 5. Unused cost

Omission needs no task or table entry. Two enabled wrappers cost 32 bytes total plus 48 bytes of D06 entries and 8 bytes of synthetic provider state. A pointer, cutoff and phase suffice for ownership, live allowance and lifecycle. Freezing retains storage and consumes an opportunity even without a resume. Omit the slot to recover that opportunity. Budget private VM heap, native stack, guard, timer, outbox, GC peaks and linked helpers separately. These host sizes exclude all such backend costs.
