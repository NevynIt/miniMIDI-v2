# D08 planner review 2

**Approve.** The refined guide resolves the backlog question from pass one. All three predecessor handoffs trace to draft 9037ead3e9da99be6885be241258c52532b407ff. Comparing headers showed only comments and a compile-time reducer check changed. No new fields, variants or runtime dispatch.

## 1. Independent extension

[Probe](client.cpp) binds a four-bit enable mask to a single toggle reducer. A repeated toggle would undo a valid edit, so duplicate handling matters. A MIDI port and a byte stream each submitted sequence 1 at revision zero. Disconnecting the first before dispatch consumed one service step with an offline receipt. The second changed zero to four. Duplicate submission failed. The reattached writer's outdated request retired stale, then a fresh request against the observed revision produced six at revision two. Idle cleared identity. Both depths passed.

## 2. Remove the examples

Isolated header and client passed with GCC 12.2 on x86-64. Only D02 and transitive D01 headers were needed. Run from repository root with this review checked out.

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
extract 2cbc01a0872cbb756144ddc8b7665a0d90189513 D08/v2
src=$p/D08/reviews/planner-2/client.cpp
flags="-std=c++17 -Wall -Wextra -Werror -O2 -I$t"
echo '#include "D08/v2/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
for mode in '' -fsanitize=undefined; do
  c++ $flags $mode "$src" -o "$t/test"
  UBSAN_OPTIONS=halt_on_error=1 "$t/test"
  if sed 's/step<toggle>/step<nullptr>/g' "$src" |
    c++ $flags $mode -x c++ -fsyntax-only - 2>"$t/error"; then exit 1; fi
  grep -m1 'step requires a non-null reducer' "$t/error"
done
```

Expected and observed per mode, exit zero followed by the intentional compile rejection at contract.hpp line 131 with the diagnostic above

```
depth=2 queue=80 peers=48 local=2 receipt=20
depth=3 queue=112 peers=48 local=2 receipt=20
```

## 3. Coverage

Executed M38 session and applied-state behavior across two bindings. By inspection of the guide and pinned draft analysis, M41/M43 map D05 input into ordered writes. M44/M45 project applied snapshots and keep browsing private. M07 must quiesce hardware before one-way startup reclamation. For Tracks, M40 needs separate Held slots for independent chord releases. Rhythm edits retain the original step and parameter across navigation. Current cables carry subsequent releases. Jump landing, choke and frame 31→0 replay belong to sequencing and V08. Reserve release and Panic service independently. No device, display, concurrent transport or full profile replay was exercised.

## 4. Planner uniformity

One M87 rule covers both depths and both ports. Deduct pending requests from depth and guaranteed steps before the cut, rejecting deficient budgets before unsigned subtraction. At depth three with one pending and two steps, two new requests fit storage but miss service. Static assertions reject that promise, zero service and physical overflow. The offline receipt demonstrates why stale work still counts. Reserve responses separately.

Serialize ingress and reads at one owner, bind one reducer per domain and keep each endpoint and unique peer alive through retirement. D07 prepared targets also survive outstanding readers. Include reducer, comparison, feedback and linked clearing helpers in D04R and D06 budgeting. The type system leaves reducer consistency and service guarantees to preparation.

## 5. Unused cost

The two-byte direct value requires no session, display or FIFO. Queue plus two peers totals 128 or 160 bytes excluding existing endpoints and reply storage. A further slot costs 32 bytes here. Each submit and nonempty step checks liveness once. Offline and stale steps avoid reduction. A matching step copies a candidate and commits a changed accepted value. The new type check adds no runtime branch. Host sizes exclude target stack, placement and timing.
