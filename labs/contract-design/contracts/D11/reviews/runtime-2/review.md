# D11 runtime pass 2 — approve

I traced 106 pinned predecessor commits and compared the revised header with draft 4f05f1b1215c4e3c31000aebc07eca3379001ed7. The bytes match. The revised guide covers full reassessment after migration, source revision retention and explicit input limits. No material runtime issue remains.

## 1. Independent extension — pass

I moved a paired block and turn between cores. Moving only the turn failed at job 1 against job 0. Moving both kept the CPU reservations valid but invalidated stationary job 2. Its original 77 frames covered one turn, completion and 13 frames of delay. Two turns require 109. At 108, deadline row 1 still failed. At 109, the original profile failed as stale despite identical image bytes. A fresh synthetic profile restored replay. The retained failure report still identified job 2 after repair.

## 2. Remove examples — pass

The new client uses only public borrowed rows, assess and standard I/O. It compiled against the isolated header tree below. Keep all backing arrays stable during each assessment and retain the corresponding source map with the returned value. The probe substitutes synthetic IDs for registry records. Real edits require independent evidence lookup and a frozen selection. Never apply delayed diagnostics to newer rows.

## 3. Coverage — pass within scope

By inspection of the pinned D11 draft inventory and revised guide, P01–18 share workload, schema and memory checks across MIDI, voices, audio and mixed jobs. P19–24 and L01–08 require inclusive helper bounds, storage readiness and route visibility from D04R, D07 and D08. HAL and E01–09 supply reservations, device tails, IRQ and DMA interference, quiescence and activation. T01–05 own normalization, linking, assessment, calibration and diagnostics. D10 catalogue checks cannot establish complete job bindings.

Retain Tracks chord and release peaks and Rhythm flip, choke and pinned asset lifetimes across frame 31/0. Keep originals and unknown fields. Recompute the restricted export loss preview and obtain consent for a separate copy after edits. V08 round trip, cancellation and playback remain untested here.

## 4. Planner uniformity — pass

A paired owner and a turn-only owner share one code reservation with distinct state cells. Both use the same per-core rule. At 96 MHz and 48 kHz each period contains 64000 cycles. The receiving core fits 40000 block, max(12000,9000) turn, 8000 service and 4000 margin. Empty reservations remain reserved. Count both turns for lead. Recheck actual owner addresses and List::fitsLead in D06. Verify all reachable SRAM, stacks, contention, deferred blocks and sustained service separately. The fixture models selected claims only.

The first-pass client also passed against v2, including external block memory refusal, unsupported evidence, maximum deferrals and one-cycle turn excess. No physical timing follows from these projections.

## 5. Unused cost — pass

On this host the 144-byte Node includes empty views. With no deadlines the checker visits no jobs for lead. Two borrowed deadlines add 32 bytes and six job visits on success. Three jobs use 96 bytes plus index arrays. By source inspection, both cores together scan six job rows for budgets. Three claims require three pair comparisons. Keep the simple scans offline with front-end limits. A cache would require scratch and invalidation on migration. No planner table, scan, synchronization or copying enters playback through this API.

## Reproduction

Expected and observed on the 64-bit host, both exit 0

```text
split rejected, job 2 needs 109, stale rejected, replay restored
Node 144 Job 32 Deadline 16 Report 20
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
mkdir -p "$t/D11/v2"
git show a72e829a8ef26c719d940765f3e17f01019c9892:$c/D11/v2/contract.hpp > "$t/D11/v2/contract.hpp"
git show 55d6e2c25de17d32af1e4de001769b2e1cb6b5fc:$c/D11/reviews/runtime-1/client.cpp >$t/first.cpp
for src in $c/D11/reviews/runtime-2/client.cpp $t/first.cpp; do
  c++ -std=c++17 -Wall -Wextra -Werror -I$t/D11/v2 $src -o $t/check
  $t/check
done
```
