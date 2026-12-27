# D04R planner pass 1 — approve

One offline rule covers native calls, members and queue operations. The isolated header removes the original D04 dependency on a concrete sampler. No material gap found. Keep domain outcomes such as a deliberately missing clip outside the generic queue.

## 1. Independent extension

I built a bounded range check with a const member and a direct free function, then exercised Queue with a default-initialized span descriptor. After reading the draft diagnostic I extended my original two-level check with a four-value service caller to test a third level. The first pair rejected endpoint 33 against 32 and accepted the corrected input. An unread failure held the only queue slot. Collection left reply 91 intact, enabled reuse and rejected the previous worker's completion. The new reply was 8. This tests serialized transitions with simulated worker outcomes only.

## 2. Remove the examples

An include-only translation unit and the executable compiled with just the pinned header, standard headers and no consumer files. No D01, processing, MIDI or old D04 source was needed. This resolves the Clip/Kit isolation failure recorded by audit 358866cc21ad0c46d3907133539fc1e47bf44939. The draft's D03R-final cdcf44caa919773c02e4480f445d1b9b5e8014ed and D01-final 1849d20afadfa6b5a44754b4488567036c44d024 are integration references. D04-final 13ef941f50d5c3601c42f372e410c6282d2c9d72 remains a separate build.

Minor editorial suggestion for Bound::including — mention beside the declaration that it returns a new total, retains no edges and needs an independent closure check. The README explains this well. GCC with the required warning flags rejected an ignored including result. No runtime bookkeeping needed.

## 3. Coverage

The following uses the pinned draft analysis matrix and audit crosswalk by inspection. Only the range calls, admission checks and queue transitions above are independent executions.

| Units and capabilities | Treatment and evidence |
|---|---|
| L01–02 M13,21,27 | Direct prepared route request and scalar access. R223 boundary order and R224 coherent batches belong to the owner. |
| L03–04 M38,31,32 | Compose bounded requests with revision publication. R240 peer identity and R262 undo exceed local ticket semantics. |
| L05–06 M71,74,73 | Compose indexed lookup and deferred ranges. R263 generation lifetime and R264 failed flush require separate asset and transfer retirement. |
| L07–08 M75,76,80,82 | Direct R230 fixed conversion can use one 32-frame shape. Defer R273 save stages and keep unbounded import offline. |
| P01–07, P08–18 | Compose D02 expansion and release budgets with direct controls and lookup. Multiply calls by lanes, operators, layers and repeats. R245–249 show why one voice count cannot price a graph. |
| P19–24 and I01–11 | Bound every reachable import or reject it (R252/R266). D03R owns service turns. R269 refill, surface feedback and Lua progress need independent scheduling evidence. |
| E01–09 and T01–05 | Engine and tools own target ABI, activation, SRAM placement, IRQ interference, complete dependency checks and replay. No implicit library jobs. |

For Tracks and Rhythm distinguish ready, deliberate absence, late and saturation. Successful empty content can cut a lane. Pending at cutoff requires silence and later drain without replay. Busy accepts nothing. Preserve pinned generations, independent Tracks polyphony, stale releases, choke and automation. V08 still needs R200 repeated and missing flips through 24000 frames and compensated remote replay. No musical behavior inferred from this diagnostic.

## 4. Planner uniformity

The same fits operation covers a direct two-unit block call and a service-only submission sized by Pool::capacity. For synthetic profile 7 the pair costs 5 + 2 × 6 = 17 and the outer service call costs 11 + 2 × 17 = 45. A 44-cycle allowance fails even at smaller demand. Wrong build, oversized child, service from block and overflowing multiplicity all fail. An invalid sum remains invalid after another addition. These are arithmetic inputs, not measured cycle bounds.

Keep all four metadata fields. Profile selects exact evidence, path restricts callers, limit bounds one invocation and cycles prices it. Validate wide values before conversion. Verify actual edge coverage, indirect targets, unit definitions, lifetimes and recursion offline. A valid sum cannot discover omitted calls. Charge inclusive roots once per invocation and budget service, handoffs and interference separately. Reject missing evidence. Queue acceptance supplies no completion deadline.

## 5. Unused cost

GCC 12.2.0 x86-64 at -Os reported direct versus enabled text/data/BSS of 112/0/0 and 1294/0/24 bytes. Enabled includes main, assertions and printing, so the text difference cannot isolate queue code. Both objects retained 11-byte pairFits and 37-byte fourFit bodies. Neither listed a Bound symbol. The 16-byte bound type required no stored plan here. The enabled one-slot pool used 24 bytes plus 16 per live ticket outside it.

At capacity N budget N probes per submit and N per start, indexed terminal handling and small record copies. Count queued, active and unread results, pinned external storage, synchronization and serial lifetime. Keep shutdown outside PB. D05 must confirm physical retirement separately from queue consumption. Recheck linked helpers, SRAM closure and cadence across desktop/WASM, Pi, mobile and both MCU families in applicable validation. No timing or concurrent execution qualification.

## Local reproduction

From this review directory with Debian GCC 12.2.0. The draft has no publication page. Local verification covers the standalone review and exact downloadable source layout only. No host dependency.

~~~sh
tmp=$(mktemp -d)
git show 2de4a1619f9608d0a5c648e37e1a74a2692409ea:labs/contract-design/contracts/D04R/v1/contract.hpp > "$tmp/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$tmp"
echo '#include "contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags client.cpp -o "$tmp/client" && "$tmp/client"
for option in -DDIRECT_ONLY ''; do
  c++ $flags -Os $option -c client.cpp -o "$tmp/test.o"
  size "$tmp/test.o"
  nm -S "$tmp/test.o" | grep -E 'pairFits|fourFit|pool|Bound'
done
~~~

Expected and observed silent include success, executable exit zero and this trace.

~~~text
inclusive=45 reply=8 pool=24 ticket=16 bound=16
~~~
