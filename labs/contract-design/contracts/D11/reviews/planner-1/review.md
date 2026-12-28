# D11 planner review 1

**Approve.** One offline assessment covers unequal core budgets, shared code and different job shapes. The grade remains conditional on a complete trusted projection. No physical deployment is qualified here.

## 1. Independent extension

[Client](client.cpp) moves a service with external storage between cores while keeping the synthetic image bytes fixed. One owner runs both block and turn work. Two others run turns only. With one deferral and three frames of delay, the first owner's lead rose from 99 to 131 frames. At 130 the report identified deadline row 0 and job 1. At 131 the old profile failed stale. Unsupported evidence failed closed. Matching replay evidence restored replay only. A block reference to external claim 4 then failed at job 0. Restoring the original memory view recovered the accepted selection. The sink check independently accepted 51 and refused 52 at field 8.

## 2. Remove the examples

Isolated header and client passed on GCC 12.2 x86-64. D10 and D06 share D03R and its D02 and D01 dependencies. D07 readiness and D08 route validation remain composition obligations. From repository root with this review checked out run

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
extract 4f05f1b1215c4e3c31000aebc07eca3379001ed7 D11/v1
flags="-std=c++17 -Wall -Wextra -Werror -O2 -I$t"
echo '#include "D11/v1/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
for mode in '' -fsanitize=undefined; do
  c++ $flags $mode "$p/D11/reviews/planner-1/client.cpp" -o "$t/test"
  UBSAN_OPTIONS=halt_on_error=1 "$t/test"
done
```

Expected and observed per mode, exit zero

```text
lead=99/131 node=144 job=32 claim=20 report=20
```

## 3. Coverage

Executed M87 projected assessment and diagnostic indices. By inspection, M85 must normalize aliases, aggregate simultaneous releases and fan-in, reject duplicate dimensions and prove complete memory and port closure. M86 verifies D10 placements, groups and actual linked bytes. M88–89 map rows to source paths and supply replay and calibration evidence. The probe uses synthetic identities and costs. It exercises no compiler, registry, browser or hardware.

Tracks sustained voices need release capacity across scene changes. Rhythm flips and choke need pinned assets and readiness across frame 31→0. Keep unrestricted source, opaque fields and archive assets. The adapter reports unsupported, approximated and discarded features before consent tied to revision, profile, report and separate output. Edits invalidate consent. No format branch belongs in assess. Interchange and V08 replay remain untested here.

## 4. Planner uniformity

The same rule applies at 48 and 24 MHz with 48 kHz audio. The first core sums 600 PB cycles and admits turns individually against 300. The second allows 200 per turn. Both account for mandatory service and margin. Moving a 150-cycle turn fits both CPU budgets while changing the rotation. Count every scheduled slot on the affected core including frozen slots. Check both cores again with D06 before activation. Keep arrays stable during each assessment and re-intern any edited configuration. Validate worst-case helper multiplicities, device latency, cross-node transport and actual readiness separately.

Editorial suggestion for the deadline paragraph — when moving a job, recompute deadlines for every service on both the old and new cores. The failing row can belong to an untouched owner. Existing fields already identify it.

## 5. Unused cost

The host Node holds 144 bytes even with empty lists. Four jobs add 128 bytes and five claims add 100, excluding index arrays and other borrowed tables. Shared code occupies one 2048-byte reservation with three separate 64-byte state cells. The external service adds 256 bytes. Claim overlap and repeated-owner comparisons are quadratic offline. Each deadline scans the jobs once. No target-side report, solver, heap or per-block assessment is required. Deployment still pays for the actual bindings, schedule and readiness checks. Host sizes establish no target timing.
