# D11 runtime review 1 — approve

The offline projection keeps planner work out of playback. No shared API change requested. I followed the draft handoff through 102 predecessor commits. Execution below covers the header in isolation. The evidence and allocation rows are synthetic.

## 1. Independent extension — pass

I combined a block and turn on one owner with two independent turns on another core. At 48 kHz both 120 MHz budgets consume exactly 80000 cycles including service and margin. The first core requires (1 + 2 + 1) × 32 + 5 = 133 frames. The second requires (2 + 0 + 1) × 32 + 7 = 103. Both passed together. Dropping the second to 102 identified deadline row 1 and job 3. Maximum unsigned deferrals also failed without wrapping. Restoring the selection recovered replay. This executes assessment only. A dispatch alone cannot guarantee completion.

## 2. Remove examples — pass

The isolated tree used just the five final dependencies and draft below. Public arrays and one assess call per snapshot suffice. Keep arrays and nested indices stable during the call. The report survives their retirement. A real producer must independently freeze and intern each complete selection and verify actual image bytes. Synthetic Build values test control flow only.

## 3. Coverage — pass within scope

By inspection of the draft analysis matrix and assess loops, P01–18 can charge MIDI fan-in including carried releases, voices, audio histories and shared code separately from per-owner work. P19–24 and L01–08 need bounded helper multiplicities, asset pins, control visibility and service peaks. D04R owns inclusive calls, D07 readiness and D08 boundary application. HAL and E01–09 must supply board reservations, DMA and IRQ interference, quiescence and D10 activation proofs. T01–05 own normalization, linking, assessment, evidence and diagnostics. Missing reachable claims or omitted jobs cannot be inferred by assess.

Preserve Tracks chords and Rhythm flips, choke and replacement lifetimes as distinct workload peaks. Keep unknown bytes and assets in the editor. Require a revision-bound loss preview and consent for a separate restricted copy. V08 still needs round-trip, cancellation and ordered frame 31/32 replay. No codec or hardware behavior was tested.

## 4. Planner uniformity — pass

The same node accepted direct and context catalogue rows, an SRAM-only block and turns with external data. Moving the block to that data failed on claim 2. A 70001-cycle turn exceeded its reserve by one. Unsupported evidence refused the restored graph. No per-module switch was needed. Catalogue membership does not prove job binding.

D06 period and List::fitsLead agree with the tested boundaries by inspection. Charge one potentially maximal turn per core, sum every block and reserve mandatory service even under deferral. Prove total skipped blocks, frozen slots, device tails, queue throughput and all extra pipeline turns independently. Recheck actual owner addresses with Core::prepare. Never treat replay as permission for deployment.

## 5. Unused cost — pass

On this host Node stays 144 bytes even with empty deadline, demand and connection views. Adding two deadlines costs 32 bytes in borrowed rows and eight job visits on success versus zero deadline visits when absent. Four jobs cost 128 bytes excluding referenced claims. The successful probe also incurs six job-pair checks, three claim-pair checks, eight core/job visits and six memory indices. These are source counts, excluding catalogue and evidence work.

Retain the simple scans for small plans. Cap front-end counts before processing large files since 10000 claims alone imply 49995000 pair comparisons on success. If needed, precompute per-core turn counts in host scratch. No target allocation, polling, copies, synchronization or dispatch are required by the checker when kept offline. This establishes no physical cycle bound.

## Reproduction

Expected and observed on the 64-bit host, exit 0

```text
lead row=1 job=3 replay restored; Node=144 Job=32 Deadline=16
```

```sh
set -e
t=$(mktemp -d)
c=labs/contract-design/contracts
for pair in D01:1849d20afadfa6b5a44754b4488567036c44d024 D02:29dfd601b3bfb0fe36403539b1da50f6165921b1 D03R:cdcf44caa919773c02e4480f445d1b9b5e8014ed D06:bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0 D10:9f8c4f2eeaf93f0e761728ff3ca1c42e88dbed42; do
  dir=${pair%:*}/final
  mkdir -p "$t/$dir"
  git show "${pair#*:}:$c/$dir/contract.hpp" > "$t/$dir/contract.hpp"
done
mkdir -p "$t/D11/v1"
git show 4f05f1b1215c4e3c31000aebc07eca3379001ed7:$c/D11/v1/contract.hpp > "$t/D11/v1/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I$t/D11/v1 $c/D11/reviews/runtime-1/client.cpp -o $t/client
$t/client
```
