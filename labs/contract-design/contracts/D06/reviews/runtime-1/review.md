# D06 runtime pass 1 — approve

No material API gap found. I followed 57 predecessor commits from the draft handoff. The isolated probe uses the pinned D03R header and its D02 and D01 dependencies. D04R and D05 inform admission and external service only.

## 1. Independent extension — pass

A mutable pulse advances a synthetic release-relative clock. A separate service returns idle. The second core has no entries. At 1.5 MHz and 48 kHz the synthetic period is 1000 cycles. With 150 service, 50 margin and 100 RR protected, the latest RR start is 700. Starting PB at 501 and using 200 deferred the turn. Starting at 500 admitted it exactly. A 201-cycle PB starting at zero deferred RR despite spare time. The empty core reported late at 1001. An idle grant did not satisfy the separate monitor. Missing at 11 and progressing late at 12 reported both misses and rearmed for 14.

## 2. Remove the examples — pass

Only contract headers and the standard library were needed. Public bind accepted a block member and a no-argument member without a registry or port copy. The test clock supplies elapsed observations only. Core owns sequencing and gating. Keep plans, arrays and contexts stable until quiescent. Wrappers must discard failed outputs before later PB readers because tick deliberately continues the list.

## 3. Coverage — pass within scope

Executed timing and admission cases above. By inspection of v1/analysis.md and README

* P01–07 ordered MIDI, mixing, modulation and transport use PB. Budget expansions, releases and coherent route publication. P08–16 synth, sample and effect jobs need actual operator, layer, steal and tail bounds. Tracks and Rhythm require scene bursts, repeated flips, missing assets, stale releases, choke and independent sustained Tracks chords in V08.
* P17–22 conversion, analysis, VM, recording and CV compose inclusive calls or PB jobs. Snapshot data before delayed service. Reject unbounded interpreter paths. D09 owns Lua slicing.
* P23–24 and surface service can use RR only with proven lead. Count total deferrals per rotation, completion block, additional turns and external delay. Mandatory HAL deadlines need independently reserved service. D05 owns actual retirement. R275 bank and priority evidence requires bus and IRQ accounting even during autonomous DMA.
* A stuck entry cannot return a report. An independently progressing supervisor must detect missing completion. I did not simulate a hang, physical concurrency or wire deadlines.

## 4. Planner uniformity — pass

One prepare call admitted the mixed and empty plans. Reusing the same owners across cores was rejected without replacing the prior schedule. A skipped release invoked no clock and the original block 9 still ran. Stopped setup compares addresses pairwise. Check hidden aliases, rates, binding lifetimes, simultaneous resources and actual linked closure independently. Sum PB, reserve the maximum eligible RR and add service and margin. Do not spend apparent slack twice. Include submission, publication and output disposal. Recheck elapsed time after external work against the original release.

## 5. Unused cost — pass

The empty tick took one timer read and no provider calls. One PB plus deferred RR took four reads, granted RR five. Each invoked entry pays one indirect call. No work stealing, per-sample synchronization or automatic Cadence state. The generic empty core still pays cursor storage, list tests, report initialization and final deadline check. Keep one path unless target measurements justify splitting it.

Host Core, Entry, Plan and Report measured 32, 24, 56 and 24 bytes. Arm GCC 12.2.1 M0+ -Os emitted 326 bytes for tick with my clock, 18 for drive and 14/10 for pulse/service thunks. Division calls occur in validation and preparation. The tick body itself calls memset at offset 0x12 in this object. Include that helper in the SRAM closure and timing margin even with no jobs. Check linked output before adding any custom clear. Symbol lengths exclude helper work, stack, actual clock reads and contention. No cycle qualification follows.

## Local reproduction

From repository root, GCC 12.2.0 host. Expected and observed exit zero with

```text
lag=1 turns=1 over=1 late=1 sizes=32/24/56/24
```

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D06/reviews/runtime-1/client.cpp
for pair in D01:1849d20afadfa6b5a44754b4488567036c44d024 D02:29dfd601b3bfb0fe36403539b1da50f6165921b1 D03R:cdcf44caa919773c02e4480f445d1b9b5e8014ed; do
  d=${pair%:*}/final
  mkdir -p "$t/$d"
  git show "${pair#*:}:$c/$d/contract.hpp" > "$t/$d/contract.hpp"
done
mkdir -p "$t/D06/v1"
git show b574371077555f1b0df48c25df9560177d002b39:$c/D06/v1/contract.hpp > "$t/D06/v1/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D06/v1"
c++ $flags "$src" -o "$t/client" && "$t/client"
arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -c "$src" -o "$t/p.o"
arm-none-eabi-nm -SC "$t/p.o"
arm-none-eabi-objdump -drC "$t/p.o"
```

Repeat cutoff, overrun and missed progress on PC/WASM, Pi, mobile and RP2040/RP2350. Hardware timing and watchdog recovery remain unqualified.
