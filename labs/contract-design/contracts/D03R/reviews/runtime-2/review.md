# D03R runtime pass 2 — approve

No material issue remains. I followed 34 predecessor commits through handoff.json. All three initial reviews pin 6badfa06091eb0c5f6b173d34bfefb3ad7eed6c0. The v2 header diff only clarifies native mode tokens and RR-only omissions. The revised explanation also accounts for predicate copies and separately emitted callees.

## 1. Independent extension — pass

The new probe couples a bounded counter step to a PCM state stamp and separately instantiates the step alone. Zero limit failed preparation. After one service grant the combined job wrote 1 throughout a window. On the next grant it changed the first sample to 2 and faulted, leaving 1 at the end. Owner discard cleared the failed destination before reuse. RR stopped on that instance while the independent counter progressed to idle. After stop and prepare the combined job rendered zero. This exercises the actual Job and native exports with a deliberately partial provider.

## 2. Remove the examples — pass

The isolated tree contained only D03R v2 and the approved D01 and D02 headers. The RR provider supplied neither Ports nor process. The added macro comment suffices to select rr and both. No demo, prior D03 implementation or scheduler was needed. Keep D04R migration separate.

## 3. Coverage — pass within scope

Executed RR-only and combined output paths. Remaining mapping by inspection of the pinned D03 audit coverage.csv (358866cc21ad0c46d3907133539fc1e47bf44939), draft analysis and v2 responses.

* P01–07 routing, generation and recording compose ordered D02 windows and D01 views. Bound expansion and releases per output. Retained history needs separate storage.
* P08–13 synth, kit and rack jobs share kernels with private contexts. Optional ranks support selection. Consumers own same-key FIFO, pedal, tails and layer costs. Keep Tracks and Rhythm replay of repeated flips, missing hits, stale releases, choke and CC alongside independent sustained chords in V08. A rank cannot identify a previous occupant.
* P14–18 effects and analysis use pinned arenas and bounded source or sink work. Capture snapshots before RR. P19–20 mixed ports fit typed jobs. VM bounds and Lua suspension need separate evidence.
* P21–22 capture and CV depend on HAL staging and retirement. P23–24 room and refill can use the tested service-only shape. Device deadlines, UI, transport and tooling remain with their owners.

## 4. Planner uniformity — pass

Match Work rate, entries and port dimensions to grants and live bindings, then check schema, lifetime, capacity and inclusive cost before prepare. The same rule allows Tick without PB and requires one exclusive PCM output for Stamp. A service-only plan cannot run Stamp. Selecting pb for its native export fails at compile time. Dimensions alone cannot prove execution cost. Serialize all access. Budget a 64-byte failed output clear here, plus any owner cleanup. Synchronize cross-owner publication and confirm DMA retirement before reuse. No waiting in either entry.

## 5. Unused cost — pass

Both jobs measured three bytes on the host. Adding PB required no retained port, block or voice state. Arm GCC 12.2.1 M0+ -Os emitted no tick_pb. Each RR wrapper is 18 bytes and directly calls its own 28-byte body. The stamp_pb wrapper is 26 bytes and calls a 66-byte body. Charge separate template copies and linked helpers. Successful Stamp visits 32 samples after the initial store. Tick does one comparison and at most one increment. No event traversal or rank storage in either job. Optional Voices<N> adds N ranks and one count. Charge up to N visits per selection and N² for N occupied refreshes, plus predicate captures and execution.

Bind playback code, tables, stack and state to internal SRAM. Count IRQ, bus interference and scheduler margins. Repeat entry isolation, fault recovery and rank checks on RP2040/RP2350, Pi, desktop, mobile and WASM. Host execution and object inspection give no physical timing or concurrency qualification.

## Reproduction

From repository root, GCC 12.2.0 host. Expected and observed exit zero with

```text
partial=2/1 reset=0 sizes=3/3
```

The final negative compilation failed as expected with static assertion “entry mismatch” and a secondary missing stamp_rr diagnostic.

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D03R/reviews/runtime-2/client.cpp
mkdir -p "$t/D01/final" "$t/D02/final" "$t/D03R/v2"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$c/D01/final/contract.hpp > "$t/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$c/D02/final/contract.hpp > "$t/D02/final/contract.hpp"
git show ec162891b90ba722e8bab6e0e0d4f1d51ec1dd71:$c/D03R/v2/contract.hpp > "$t/D03R/v2/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D03R/v2"
c++ $flags "$src" -o "$t/client" && "$t/client"
arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -c "$src" -o "$t/p.o"
arm-none-eabi-nm -SC "$t/p.o"
arm-none-eabi-objdump -drC "$t/p.o"
! c++ $flags -DREJECT -c "$src" -o "$t/no.o"
```
