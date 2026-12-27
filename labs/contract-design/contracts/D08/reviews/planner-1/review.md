# D08 planner review 1

**Approve.** The same admission and recovery rules worked across both stream types. No additional variants or planner fields needed.

## 1. Independent extension

[Probe](client.cpp) binds a signed trim register to a serialized edit owner. It initializes zero explicitly, queues changes against the same snapshot and checks that pending writes remain invisible. Both runs filled the ring, retried the same sequence after busy, then refused a candidate after writing 7 privately. Applied state stayed at 4 and revision 1. The deeper ring also retired two stale requests before the refusal. Detach and reattach before dispatch produced offline for the old generation. Fresh sequence 1 applied −2. The generic C++17 caller needs `q.template step<replace>()` because its depth depends on a template parameter.

## 2. Remove the examples

Header alone and probe passed with GCC 12.2 on x86-64. From repository root with this review checked out, extract only the required headers. D04R and D06 govern budgeting and D07 governs prepared lifetimes. None adds a compile dependency here.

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
extract 9037ead3e9da99be6885be241258c52532b407ff D08/v1
flags="-std=c++17 -Wall -Wextra -Werror"
echo '#include "D08/v1/contract.hpp"' | c++ $flags -I"$t" -x c++ -fsyntax-only -
c++ $flags -I"$t" "$p/D08/reviews/planner-1/client.cpp" -o "$t/client"
"$t/client"
```

Expected and observed with assertions enabled, exit 0

```
depth=1 domain=48 endpoint=524
depth=3 domain=112 endpoint=144
value=2 peer=24 receipt=20
```

## 3. Coverage

Executed M38 edit ordering and recovery at the public API boundary with D02 ports. By inspection of v1 analysis and header, M41/M43 map D05 input into ordered Value writes. M44/M45 project applied snapshots and keep pages local. M40 and APC need one Held per independent release before merging, plus reserved drain capacity. The reported 129 releases need at least three empty 51-event windows on one sink. M07 must quiesce views before Startup.take(). Headless plans omit both boot and display objects.

Tracks chord releases need separate captures through a launch. Rhythm held edits retain step and parameter across page changes. The sequencer owns landing, choke and frame 31→0 ordering. Cable changes redirect future messages without synthetic cleanup. Panic needs independent service even at full depth. These are inspection findings. Physical teardown, concurrent transport, feedback and Circuit replay remain untested here.

## 4. Planner uniformity

For M87, require backlog plus admitted burst to fit depth and guaranteed steps before the promised cut. Count stale and offline requests too. The empty-ring static checks reject one excess slot or one missing service step for both bindings. A three-slot ring with two guaranteed steps cannot promise all three by the next cut. Reserve receipts or snapshot recovery separately. Keep the serialized domain, unique peer per endpoint/domain, endpoint and referenced generations alive through retirement. Include reducer, comparison, publication and response service in the target budget.

Optional README clarification for the boundary paragraph — subtract existing backlog from both available slots and guaranteed service before admitting new edits. This applies equally to score swaps and routing.

## 5. Unused cost

The scalar alone occupies two bytes with no session or queue. Adding a domain and peer costs 72 or 136 bytes here, excluding the existing endpoint and temporary receipt. Each additional slot costs 32 bytes for this layout. A peer retains the endpoint binding, liveness operation and generation/sequence watermark once per stream/domain. Each request retains its own session to survive reconnect, sequence for correlation and expected revision for conflict detection. One liveness call per submission and one per nonempty step suffice. A matching step copies one candidate and only commits a changed accepted value. Large states should use pinned indexes. Host sizes exclude target stack, generated code and timing.
