# D04 planner review 1 — approve

One serialized queue suffices for both clip readiness and a D01 transfer descriptor. Direct calls and the optional trim export compose without a service registry or additional scheduler slots. I found no material gap in the supported single-owner model. Three clarifications would make correct use easier.

## Requested edits

1. **Minor, asset preparation.** Beside Loads and atHit, say explicitly that Byte is a checked local Kit index within one immutable catalog generation. Validate the original wide selection against the bank count before narrowing. A program library index of 256 narrowed first would silently select 0. The generic queue cannot infer a bank and lookup cannot recover the lost bits. Resolve stable identities once as in R263. Keep one byte per request with no PB lookup or additional tag. Document that a consumed Clip still requires its PCM pinned through D03 stop and any other readers. In the example the static arrays hide this second lifetime.
2. **Minor, recovery.** Put the queued cancellation recipe from analysis beside start and fail. A queued ticket cannot be failed directly. During shutdown start in FIFO order and fail unlaunched items, confirm quiescence for active ones and drain terminal tickets. My launch-refusal test showed a successful failed-result drain still leaves the D01 receive hidden until complete(false). Include one such test for D05 handoff. Keep the two obligations separate. Account for up to N scans of N slots when draining an entirely queued pool, outside PB. R215 and R238 support retaining storage through actual retirement. No forced reclaim or second cancellation API.
3. **Minor, handoff accounting.** Near submit require distinct ticket storage for each live request, as the README already does. An accepted submit can overwrite the caller's only handle to an earlier terminal result. Also make explicit that atHit clears its destination even on stale, whereas poll preserves the destination unless successful. Use a fresh candidate clip per decision. This avoids overwriting a prepared hit during error handling. No extra fields or branches.

## Uniformity and admission

* Keep the scalar Trim, explicit 32-frame pack and Routes selector. The selected index, pending index and waiting bit distinguish applied from accepted even with 256 legal choices. No sentinel or channel-specific variant needed. Check both complete alternatives offline, including note ownership across cable edits (R223), and publish the index once before readers. R224 coherent batches and R240 remote revisions remain above this local interface.
* The eleven statuses have distinct uses. In particular busy admits nothing, pending and late retain the slot, absent is a deliberate musical decision and failed consumes without data. Do not retry a missed hit. Retain the five phases and ticket owner, index and sequence for cross-pool rejection, direct completion and reuse protection. Serial exhaustion requires a drained session replacement. At 1500 accepted submissions/s the ceiling is about 33.1 days. Check session length or schedule retirement offline.
* Budget queued, active and unread results together. My two-slot pool still rejected a third submission after reverse completion. No request count alone proves a response deadline. Bound producer bursts, worker availability and owner drain cadence separately or declare a fallback. At N=2 one submit and one start cost at most four slot inspections plus descriptor copies. Finish and poll are indexed. Keep fixed small record types, cap N by actual storage and call budget and count template specializations in the linked image. R269 deferrals and R279 stalls rule out assuming a fixed number of service turns.
* My audio path pays for a two-event one-lane sampler, 32 gain operations, one trim read and 32 packing iterations reading 64 and writing 96 bytes. Include dispatch, D01 rotation if used, synchronization, linked helpers and interference. A 96-byte Packed24 needs 128 reserved bytes in a cell arena. The demo computes both dry and wet paths even when dry is selected. Charge both. File search, parsing, hash checks and unbounded imports stay outside PB.
* Tracks and Rhythm retain one call shape. The example verifies a ready flip, stale release, absent cut, late cut and separate saturation refusal. My frame-31 late cut suppressed the second sample of a negative transient. The earlier completion drained separately and never changed the pinned plan. V08 still needs R200 repeated and missing flips, sustained B, independent Tracks polyphony, choke, automation and compensated remote timing. Repeat pressure and retirement on PC/WASM, Pi, mobile and RP2040/RP2350 as applicable. V04/V07 must establish service cadence and physical transfer safety. No timing or concurrent execution qualification here.

## Reproduction

I ran the independent clip, route and PCM client before opening examples or research, then extended it with D01 launch refusal. Both executables exited zero with Debian GCC 12.2.0. The invalid route 2 left plan 0 live, the accepted edit waited for boundary and invalid trim 32768 preserved 16384. The queue rejected stale failure after reuse and distinguished late from an empty successful load. The D01 case uses a reserved transfer, never an expiring local edit pointer.

The D03 final handoff pins the reviewed refinement through both approvals. Its first-pass chain supplies D02-final transitively and agrees with D04 on D01-final. From this review directory with standard headers:

~~~sh
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D02/final" "$tmp/D03/final" "$tmp/D04/v1"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$root/D02/final/contract.hpp > "$tmp/D02/final/contract.hpp"
git show 0620a6f305562ab0af654d2689dea2aded1c5a2c:$root/D03/final/contract.hpp > "$tmp/D03/final/contract.hpp"
pin=485e0c0fcf4e5dc0ccc188689c5f4d724c990eac
git show "$pin:$root/D04/v1/contract.hpp" > "$tmp/D04/v1/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$tmp" client.cpp -o "$tmp/client" && "$tmp/client"
git show "$pin:$root/D04/v1/examples.cpp" > "$tmp/D04/v1/examples.cpp"
(cd "$tmp/D04/v1" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
~~~

~~~text
route=1 full=1 late=1 tail=-1000/0 packed=0,24,252
failedReply=99 hidden=1 retired=0
Tracks dry 16384 wet 8192 off -4096 absent 0 late 0 busy 1
Rhythm dry 16384 wet 8192 off -4096 absent 0 late 0 busy 1
queue 72 ticket 16 clip 16 packed 96
~~~
