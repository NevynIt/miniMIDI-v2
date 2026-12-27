# D04 planner review 2 — approve

All three first-pass clarifications are present in the public header. The responses match the observed behavior. Both first reviews pin draft 485e0c0fcf4e5dc0ccc188689c5f4d724c990eac. D02-final remains a transitive dependency through D03. No new provider variant, public field or service dependency is required.

## Admission and lifetime

* **Prepared binding.** Routes<3> rejected choice 3 without changing plan 0 and applied choice 2 at the boundary. Lookup rejected key 256. The owner checks the original index against the pinned generation before narrowing to Byte. Queue consumption does not release the PCM. My D03 sampler read the prepared hit after queue slot reuse, with storage pinned through stop.
* **Capacity and order.** An unread result and a queued request filled both slots. After consuming the result I reused the first slot. The older queued request still dispatched first. Its late decision supplied silence at frame 31, cutting the clip's third sample (1200). The request remained live for start, failure and drain. No replay or per-frame polling.
* **Output semantics.** Separate tickets preserved outstanding obligations. Stale poll preserved a prefilled clip, stale atHit cleared it, and failed poll preserved the previous reply. A nonempty clip with null data returned invalid at cutoff, cleared the candidate and consumed the ticket. A second poll was stale. Direct delivery into a fresh candidate therefore preserves the public distinction between these operations.
* **Shutdown.** The example rejected failure of a queued request. After dispatch without launch, fail and poll retired the queue result. The D01 slot remained hidden until complete(false), then all 32 samples were silent. Keep this separation for D05. Shutdown costs up to N² queued slot inspections plus indexed retirement outside PB. Active workers still need confirmed quiescence.

## Uniformity and budget

One queue handles clip and transfer descriptors. The two-slot load pool measured 56 bytes here versus 72 in v1. Include live tickets, echoes, alignment and payload lifetime separately. Rebuild consumers together for the changed private layout. Budget at most 2N inspections for one submit and one start, then indexed completion and consumption. Include queued, active and unread results in capacity. Bound worker delay and drain cadence independently or admit an explicit fallback.

The dry fixture can skip stateless Gain. Reserve the wet maximum including one trim read, 32 scales and 32 packing iterations. Continuous transmission needs a pack every block. Include sampler, D02 preparation where live, dispatch, helpers and synchronization. Persistent effects need their own continuity decision. No extra scheduler slot or arithmetic format selection is introduced.

Tracks and Rhythm share the prepared, absent, late and saturated outcomes. V08 still needs repeated and missing R200 flips, sustained lane B, independent Tracks polyphony, choke, automation and compensated remote replay. Repeat pressure and retirement on PC/WASM, Pi, mobile and RP2040/RP2350. Host checks do not qualify physical service cadence, DMA visibility or concurrent timing. Those remain V04/V07 work.

## Reproduction

I ran my independent client before opening the example or responses. From this review directory with Debian GCC 12.2.0 and standard headers, both executables exited zero.

~~~sh
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D02/final" "$tmp/D03/final" "$tmp/D04/v2"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$root/D02/final/contract.hpp > "$tmp/D02/final/contract.hpp"
git show 0620a6f305562ab0af654d2689dea2aded1c5a2c:$root/D03/final/contract.hpp > "$tmp/D03/final/contract.hpp"
pin=412304002da6ad085e61a57fb3d810debc75ef25
git show "$pin:$root/D04/v2/contract.hpp" > "$tmp/D04/v2/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$tmp" client.cpp -o "$tmp/client" && "$tmp/client"
git show "$pin:$root/D04/v2/examples.cpp" > "$tmp/D04/v2/examples.cpp"
(cd "$tmp/D04/v2" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
~~~

~~~text
route=2 pool=56 malformedFrames=0 hit=2400,1800,0
Tracks dry 16384 wet 8192 off -4096 absent 0 late 0 busy 1
Rhythm dry 16384 wet 8192 off -4096 absent 0 late 0 busy 1
refused hidden 1 retired 0
queue 56 ticket 16 clip 16 packed 96
~~~
