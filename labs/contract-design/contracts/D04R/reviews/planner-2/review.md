# D04R planner pass 2 — approve

All three first-pass handoffs trace to 2de4a1619f9608d0a5c648e37e1a74a2692409ea. The header diff adds only the requested explanation beside including. The responses preserve the generic call boundary and clarify who handles missed deadlines. No material issue remains.

## 1. Independent extension

My probe binds a direct changed-bit test and its caller, then checks a queue of two 16-bit requests and replies. The selected bit changed from 3 to 7 under mask 4 and stayed unchanged under mask 2. FIFO dispatch returned 4 then 2. Completing the second request first left no admission space until collection. The first request remained pending with sentinel 77 intact. Collection returned 12, freeing space for 8. The obsolete completion was rejected, failure preserved 12 and the replacement completed with 18. These were serialized owner calls with simulated results. No progress engine was needed.

## 2. Remove the examples

An isolated include and both reviewer probes built with the pinned header and standard library only. Neither old D04 nor D03R nor consumer support entered the build. The draft's D01 and D03R references remain integration evidence. Keep the approved D03/D04 pair isolated. No new code dependency, domain status or application policy appeared.

## 3. Coverage

The pinned draft analysis matrix and refined guide support the following mapping by inspection. Only the diagnostic calls and queue transitions described here were executed independently.

* L01–02 (M13,21,27) can bind direct route and value operations. The owner orders changes and commits a coherent snapshot. L03–04 (M38,31,32) compose revisions and deferred edits. Tickets cannot replace remote identity.
* L05–08 (M71,73–76,80,82) compose pinned lookup, staged ranges and save completion. Charge fixed conversion directly (R230). Keep parsing offline. A consumed reply does not retire D01 storage or prove device quiescence (R215/R264).
* P01–18 require expansion, release, operator, layer and history bounds. P19–24 and I01–11 need verified imports and separately scheduled progress. R252 and R269 warn against assuming full closure or service cadence. Engine, HAL and tools retain ABI, placement, synchronization and scheduling responsibility.
* Tracks and Rhythm require silence at a missed flip even if the previous hit is sounding. My pending poll preserved a nonzero value. The revised guide correctly assigns explicit fallback to the owner, followed by drain without replay. A prior silent selection cannot prove this musical transition. Preserve deliberate absence, saturation and worker failure separately. V08 still needs R200 repeated and missing flips, sustained B, independent Tracks chords, stale releases, choke, automation and compensated timing.

## 4. Planner uniformity

The same fits predicate checks a fixed block function and a service-only submission sized by queue capacity. The synthetic 8 + 3 total fits 11 while the original stays 8. Budget 10, wrong profile, excess units, service from block, zero multiplicity and overflow were rejected at compile time. The prior nested probe again returned 45. Keep profile, path, limit and cycles. Each checks a different admission condition.

Verify actual linked edges, multiplicities, units, widths, aliases and indirect targets separately. The total contains no graph. Avoid double charging inlined work. Count shared code once per actual copy and charge every invocation. Queue residence, active workers, unread results, pinned memory, synchronized publication and service delay require their own bounds or explicit fallback. The arithmetic tests establish no real cycle guarantee.

## 5. Unused cost

Controlled GCC 12.2.0 x86-64 -Os objects exclude main and printing. Direct versus enabled text/data/BSS measured 78/0/0 and 199/0/28 bytes. Both retained changed and touched bodies of 5 and 9 bytes. Enabling only the pool and submission added a 97-byte enqueue symbol. The 121-byte text-section increase includes object overhead. No Bound symbol appeared. Each live ticket or echo costs another 16 bytes here. Submit and start each inspect at most two slots in this configuration. Terminal operations are indexed. Budget descriptor copies, transport and retirement separately.

Recheck linked SRAM, helpers, stack, timing and concurrent handoff on RP2040, RP2350, Pi, desktop, mobile and browser builds as applicable. Physical service and DMA remain V04/V07 work.

## Local verification

From this review directory with Debian GCC 12.2.0. The refinement contains no publication page. The local check covers the review artifacts and isolated source build.

~~~sh
tmp=$(mktemp -d)
root=labs/contract-design/contracts/D04R
git show b6a557dbca673a74bfefd6e4785848857bb40afa:$root/v2/contract.hpp > "$tmp/contract.hpp"
git show e16bad76272556dd2889018cf9b6aeac422fbd5e:$root/reviews/planner-1/client.cpp > "$tmp/prior.cpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$tmp"
echo '#include "contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags client.cpp -o "$tmp/client" && "$tmp/client"
c++ $flags "$tmp/prior.cpp" -o "$tmp/prior" && "$tmp/prior"
for option in -DDIRECT ''; do
  c++ $flags -Os -DOBJECT $option -c client.cpp -o "$tmp/test.o"
  size "$tmp/test.o"
  nm -SC "$tmp/test.o"
done
~~~

Expected and observed silent include success and two zero exits with these traces.

~~~text
bound=11 reply=18 queue=28 ticket=16
inclusive=45 reply=8 pool=24 ticket=16 bound=16
~~~
