# D06 runtime pass 2 — approve

No material issues remain. I followed 61 predecessor commits. All first reviews pin draft b574371077555f1b0df48c25df9560177d002b39. The header diff tightens the declared operation types before erasure. It leaves runtime dispatch and timing arithmetic unchanged.

## 1. Independent extension — pass

A free PB operation records the absolute block in its owner. A const lvalue-qualified service member reads the same state on the same core. Starting above 2^40 verified width and persistent updates. With a synthetic 1000-cycle period, 100 service, 50 margin and 20 RR, observing 831 deferred the turn. At 830 the next tick invoked it and returned idle. These constant clock readings isolate the cutoff. The separate first-pass replay exercised nonzero durations, overrun and missed progress.

## 2. Remove the examples — pass

The isolated client needs only the public header, its D03R/D02/D01 chain and standard headers. No consumer support, adapter registry or substitute scheduler. Both deliberately unsafe builds failed at bind with the expected signature diagnostic. Copying the owner would lose the update. Narrowing time would erase the upper bits.

## 3. Coverage — pass within scope

Executed shared-state PB/RR, deferral, failed preparation and the first probe's empty peer. Remaining mapping by inspection of pinned v1/analysis.md and v2/responses.md.

* P01–07 routing, sequencing and mixing need ordered PB and simultaneous event expansion bounds. P08–16 voices, layers and effects require operator, steal and tail costs. Preserve Tracks and Rhythm scene bursts, frame 31/32 transitions, pinned generations, missing and repeated flips, choke, stale releases and independent sustained chords in V08.
* P17–22 conversion, analysis, VM, capture and CV compose inclusive calls or PB jobs. Snapshot before delayed use. Reject unknown execution bounds. D09 owns Lua slicing.
* P23–24 and surface service need proven rotation lead including deferrals, completion and external delays. Idle alone does not establish progress. Mandatory HAL work requires protected capacity independent of RR. A stuck owner needs independent supervision.

## 4. Planner uniformity — pass

The same rule admits a 30-cycle free operation and 20-cycle member under distinct list budgets. Reducing PB to 29 rejected preparation and preserved the original release and bindings. Sharing one owner across lists on one core works. The first probe also rejected cross-core sharing. Check deeper aliases, stable storage, clock profiles and rates offline. Sum inclusive PB costs, reserve the maximum RR turn and include dispatch, service, publication and margin. A failed operation must dispose of unsafe outputs before later readers. Recheck deadlines after external work and include IRQ, DMA, bank contention and synchronized retirement.

## 5. Unused cost — pass

The two negative builds confirm compile-time checks. The unchanged first probe on M0+ GCC 12.2.1 -Os still emitted 326 bytes for tick, 18 for drive and 14/10 for PB/RR thunks, matching pass one. Tick retains two indirect call sites and a memset relocation at offset 0x12. Budget the linked helper in SRAM. Each selected entry pays one indirect call. No runtime signature check, automatic cadence monitor or per-sample dispatch.

An empty core still pays cursor storage, list tests, report initialization and one timer read. One PB with deferred or granted RR took four or five reads respectively. No separate empty driver justified here. Symbol sizes and simulated timing do not establish cycle bounds.

## Local reproduction

From repository root, host GCC 12.2.0. Expected and observed zero exits and these lines in order

```text
stamp=1099511627784 reads=5 entry=24
lag=1 turns=1 over=1 late=1 sizes=32/24/56/24
```

COPY and NARROW each failed as expected with “bind a Result function taking (T&, Block) noexcept”.

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D06/reviews/runtime-2/client.cpp
for pair in D01:1849d20afadfa6b5a44754b4488567036c44d024 D02:29dfd601b3bfb0fe36403539b1da50f6165921b1 D03R:cdcf44caa919773c02e4480f445d1b9b5e8014ed; do
  d=${pair%:*}/final
  mkdir -p "$t/$d"
  git show "${pair#*:}:$c/$d/contract.hpp" > "$t/$d/contract.hpp"
done
mkdir -p "$t/D06/v2"
git show 9d1424a4071ea240fcac1e7ade44c87169586e81:$c/D06/v2/contract.hpp > "$t/D06/v2/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D06/v2"
c++ $flags "$src" -o "$t/client" && "$t/client"
for n in COPY NARROW; do
  ! c++ $flags -D$n -c "$src" -o "$t/no.o"
done
git show e09eca4d2040e394bd62c5f968ab08f1a3bd4fbd:$c/D06/reviews/runtime-1/client.cpp > "$t/first.cpp"
c++ $flags "$t/first.cpp" -o "$t/first" && "$t/first"
arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -c "$t/first.cpp" -o "$t/p.o"
arm-none-eabi-nm -SC "$t/p.o"
arm-none-eabi-objdump -drC "$t/p.o"
```

Repeat wide-clock, cutoff, overrun and progress checks on PC/WASM, Pi, mobile and RP2040/RP2350. Physical timing, concurrency and watchdog recovery remain unqualified.
