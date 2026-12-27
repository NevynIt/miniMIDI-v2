# D05 planner pass 2 — approve

All three first-pass handoffs pin cd6695bd5fdf3266b896024ea1c1b88b0fd01eab. The header diff confirms that v2 changes only comments. Both planner requests are addressed beside the relevant declarations. One duplex session owns both directions and static lane construction requires startup support. No new variant, mandatory dependency or material issue.

## 1. Independent extension

I connected a three-record control pair and an independent byte stream. ID zero failed attachment. The valid control endpoint rejected a foreign session and a coordinate of 65536. A touch and lift at the same offset survived in order. Clearing RX preserved the signed −500000 microvolt TX record. With fresh records pending in both directions I detached and reattached. Generation advanced from 1 to 2, the stale session lost access and both new windows were empty. The unrelated stream retained both bytes, including NUL. The probe checks logical serialization only.

## 2. Remove the examples

An isolated D05 include compiled before D02 was present in the scratch tree. The new client includes the documented D02 pin explicitly. The previous range probe ran after changing only its include path. Neither required processing code, a consumer library, an SDK or a driver. The refined comments remove the ambiguity about allocating two sessions for one function.

## 3. Coverage

The pinned draft matrix and refined responses support the following crosswalk. Controls, bytes, pixels and storage were exercised locally. Audio and MIDI conclusions use inspection of the pinned evidence.

* Communication and controls (P01–02, P22, I01–05) share session rules. Byte queues persist across turns. Control and MIDI windows require ordered publication, explicit clearing and space for releases. R209/R210 leave calibration, physical pacing and loss reconciliation with adapters.
* Audio (P03–18) uses separate D01 channels and directions. R219/R278 require rate, epoch and grouped readiness. A readable slot alone cannot establish deadline compliance.
* Pixels (I04–08) and storage (P21/24, L05–08) used the same range protocol. My earlier probe again retired the padded RGB565 tile while PCM was pending. A 2046-byte completion exposed no prefix, held capacity until collection and allowed a successful 2048-byte retry. A foreign ticket failed. R215/R238 require actual quiescence. Durable flush remains separate.
* P19–20, P23, I09–11 and L01–04 compose prepared views or bounded service. Engine and tools own scheduling, linking and resource conflicts. No per-voice HAL or application selector is required.

Tracks and Rhythm require enough independent buffers for scene bursts while sounding generations stay pinned. A 2048-byte mono PCM16 page lasts 21.33 ms at 48 kHz, below the archived R279 interval of 39.112 ms. Pre-stage or define a safe miss policy. Missing flips cut the lane. Pending at cutoff requires silence and later drain without replay. V08 retains repeated flips, sustained B, independent Tracks polyphony, stale releases, choke, automation and compensated timing.

## 4. Planner uniformity

One compile-time storage predicate admitted two instances of either endpoint at exact capacity and rejected a one-byte deficit for each. The prior D04R predicate again checked both submit bindings against a synthetic service budget. Neither check proves device admission. Verify stable identity, direction, lifetime, byte extent, alignment, pin/core/bus/PIO/IRQ/DMA conflicts and accessible SRAM. Price launch and completion separately from transfer residence. Each lane inspects one slot at submit and start. One dispatch covers the page. No per-cell progress call. Require synchronized retirement before reuse and separately prove service lead.

## 5. Unused cost

Debian GCC 12.2.0 x86-64 measured 40 bytes per Controls<3>, 92 per duplex control endpoint and 144 per duplex byte endpoint. One shared control generation costs 12 bytes beyond two windows here. The prior -Os objects reproduced 31 versus 154 bytes of .text and 16 versus 80 bytes of .bss for marking alone versus adding global Output and submission. Only the latter had 64 bytes of .text.startup and 8 of .init_array. Budget startup once or construct while stopped. The 56-byte lane excludes 16-byte tickets, payload and transport. No mandatory queue for direct marking.

## Local verification

From this review directory with GCC 12.2.0. The refinement has no final page. Local verification covers the committed review bundle and builds.

~~~sh
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D02/final" "$tmp/D04R/final" "$tmp/D05/v2"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 921ae0ce9ee519f2e130042d43241aa90c8d2fc8:$root/D04R/final/contract.hpp > "$tmp/D04R/final/contract.hpp"
git show 1dabf903d4132f841c0411a51803c077ef91de99:$root/D05/v2/contract.hpp > "$tmp/D05/v2/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$tmp"
echo '#include "D05/v2/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$root/D02/final/contract.hpp > "$tmp/D02/final/contract.hpp"
c++ $flags client.cpp -o "$tmp/client" && "$tmp/client"
git show 6cbf13576df7496e4f36f2cb046033f7aadba191:$root/D05/reviews/planner-1/client.cpp | sed 's@D05/v1@D05/v2@' > "$tmp/prior.cpp"
c++ $flags "$tmp/prior.cpp" -o "$tmp/prior" && "$tmp/prior"
for opt in -DDIRECT ''; do
  c++ $flags -Os -DOBJECT $opt -c "$tmp/prior.cpp" -o "$tmp/test.o"
  size -A "$tmp/test.o"
done
~~~

Expected and observed silent include success and two zero exits.

~~~text
generation=1/2 rx=0 tx=0 independent=42 window=40 pad=92 wire=144
tile=16 range=2048 last=72 edges=2 lane=56 ticket=16 controls=28
~~~

Host functional checks only. Repeat on WASM, Pi, mobile and both Pico families as applicable. V04/V07 still need physical timing, visibility and contention evidence.
