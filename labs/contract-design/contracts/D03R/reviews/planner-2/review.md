# D03R planner pass 2 — approve

All three first-pass handoffs pin 6badfa06091eb0c5f6b173d34bfefb3ad7eed6c0. Comparing the headers showed only the two requested documentation lines about export tokens and RR-only providers. The responses preserve the generic boundary. No new variant, dependency or material issue.

## 1. Independent extension

My Watch probe has both entries but no block windows. It snapshots a scalar in PB and publishes it to an owner byte on RR. Retire has only RR and consumes one credit. I rejected null setup, prepared both and checked that 23 appeared only after service. A sentinel input faulted Watch after private mutation. Its RR stopped without publishing 255. Retire still progressed to idle. After stop and fresh preparation Watch published zero from reset state. Typed and native calls used the same contexts.

## 2. Remove the examples

An isolated include and both probes compiled with only D03R, D02, D01 and standard headers. Retire needed neither Ports nor process. The macro comment now explains that omission. The original D03/D04 build and separate D04R migration do not enter this dependency closure. Keep exact schemas, construction, target ABI and entry sets pinned at linking.

## 3. Coverage

The pinned audit at 358866cc21ad0c46d3907133539fc1e47bf44939 maps 24 processing units with 46 capabilities and 33 other units with 44. I used its coverage.csv with the draft analysis and v2 responses. Executed checks are identified below. Other mappings are by inspection.

* P03–04 and P17–18 (M20,22–26,65–66) can bind planar sinks and split observation from reporting. I reran my stereo sink and tested portless PB plus RR. Persistent histories for P14–16 (M60–64) require separately reserved storage. The cited 96000-byte echo arena cannot be inferred from job size.
* P23–24 (M90,77) have an executable service-only shape. Cadence and refill latency still need proof. P19–20 (M68–70) require a bounded backend with full admitted event capacity. Native export success provides no VM or Lua guarantee.
* P01–02, P05–07 and P21–22 compose ordered D02 windows, clocks and pinned history. Budget expansion, deferred releases, recording lifetime and HAL deadlines. P08–13 (M49–59) compose shared kernels with private contexts. The first-pass rerun exercised eligible replacement and vacancy. Slot ranks alone cannot resolve repeated-key ownership, sustain or tails.
* Surface, library, engine and tool units retain their respective control, callable, scheduling and offline responsibilities. No mandatory PB instance follows from using a library.

Tracks and Rhythm require ordered flips, absent cuts, stale releases, choke and automation. Keep independent Tracks chords. Same-key FIFO, pedal, sustained lane B through 24000 frames and compensated R200 replay remain consumer and validation obligations. These probes establish no musical or hardware parity.

## 4. Planner uniformity

Both jobs have zero block windows. The same constexpr predicate admitted both with both grants, admitted only Retire with service alone and rejected Retire without service. Arity alone would misclassify Watch. The negative build deliberately exported Retire as both and failed at compile time. No provider-name switch is necessary.

This partial predicate tests entry selection and rate. Full admission additionally requires verified schemas, aliases, lifetimes, independent state, external arenas, shared image and table accounting, stack and transitive SRAM closure. Charge 51 events per MIDI input plus downstream expansion, inclusive PB, bounded service, IRQ and bus margin. Reject missing bounds. Owner disposal must protect delayed readers after failure.

## 5. Unused cost

On x86-64 both new jobs measured 16 bytes including alignment. The earlier byte-configured PB sink still occupied 3 bytes. Work is static. A separate four-slot index takes 10 bytes and neither job stores it. A directed lane can omit it. Choosing a victim and replacing it each scan at most N slots. Charge the by-value predicate and its calls. Refreshing N tails can cost N² visits.

At -Os nm reported watch_pb 68 bytes and both RR exports 16 bytes each. No retire_pb symbol. The repeated mode token is checked at compile time. These symbol sizes exclude callees and cannot establish execution time. Repeat on WASM, Pi, mobile and RP2040/RP2350 before target admission. No physical timing or concurrent execution claim.

## Reproduction

From this review directory with Debian GCC 12.2.0. Both normal executables exited zero. The isolated include succeeded silently.

~~~sh
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D02/final" "$tmp/D03R/v2"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$root/D02/final/contract.hpp > "$tmp/D02/final/contract.hpp"
git show ec162891b90ba722e8bab6e0e0d4f1d51ec1dd71:$root/D03R/v2/contract.hpp > "$tmp/D03R/v2/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$tmp"
echo '#include "D03R/v2/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags client.cpp -o "$tmp/client" && "$tmp/client"
git show da844fd4f89405829b26459eb04893ea4da9bb58:$root/D03R/reviews/planner-1/client.cpp | sed 's@D03R/v1@D03R/v2@' > "$tmp/prior.cpp"
c++ $flags "$tmp/prior.cpp" -o "$tmp/prior" && "$tmp/prior"
c++ $flags -Os -c client.cpp -o "$tmp/probe.o"
nm -S --defined-only "$tmp/probe.o" | grep -E 'watch_|retire_'
c++ $flags -DMISMATCH -fsyntax-only client.cpp
~~~

Expected and observed traces, followed by intentional negative compilation with “entry mismatch” and “no PB entry”.

~~~text
reset=0 left=0 both=16 rr=16 optional=10
same=0 flag=0 victim=0 vacant=2 PB=3 RR=16 ranks=8 work=16
~~~
