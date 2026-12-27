# D01 planner review 2 — approve

Both material requests are resolved in the pinned header and demonstrated by the refined example. No material issue remains. I followed the refinement handoff through both first reviews to their common root draft c742d54533ab58a74031e717c9111e87f3d06916.

## What changed for a developer

* **Replacement.** receive explicitly requires complete valid contents on success. My simulated adapter found the previous 500 at frame 31 before filling the window. Padding a single sample replaced it with zero. The example independently checks every tail frame over populated history. A failed transfer returned true from complete for the accepted ticket and exposed silence. An adapter must supply padding or report failure. This also covers event counts without adding a length field, scan or unconditional clear. Use edit for overlays.
* **Admission.** Both disjoint output and input were refused while output held block 9. Reads remained available and edits were excluded there. With four history blocks, advance to 13 succeeded and 14 failed intact until retirement. After reuse for block 17, the old ticket could neither release nor publish the new input. The public comments now give a planner the earliest deadline across next submission, conflicting access and recycling. Include return publication and service delay. Reject overlap even with a larger ring. Synchronized handoff, device quiescence and draining callbacks before address reuse remain explicit external duties.
* **Uniformity.** My three future slots and the example's two use the same operations. Static slots, future and history expose geometry without extra instance fields. The example's listen(const Pcm&) keeps geometry out of providers. Five reordered fields, one template, two typed transfer directions, no new variants or dependencies. Compile-time checks enforce power-of-two extent and horizon. prepare rejected an unrepresentable start. Offline checks still own exclusivity, alignment, bank placement and format-specific empty semantics.
* **Cost.** Resolve per port and index directly. No per-sample lease or reader state. Per mono track budget 512 bytes of cells plus the refinement's reported 32-byte M33 descriptor before alignment and endpoint costs. Typed clearing costs 64 logical bytes per normal rotation or failed receive and up to 512 per catch-up. Deferring a PCM-only fast path preserves one bounded recovery rule.

## Reproduce from this review directory

GCC 12.2.0, standard headers only. I ran my client before inspecting the example and responses. Both exited zero. At block 6 the invalid −5 offset aliases the +3 click if masked first. Both readers heard the click after wrap and the saturated history edit.

~~~sh
pin=22be80891589fc5e580d9a12ace36142a9969502
src=labs/contract-design/contracts/D01/v2
tmp=$(mktemp -d)
git show "$pin:$src/contract.hpp" > "$tmp/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$tmp" client.cpp -o "$tmp/client" && "$tmp/client"
git show "$pin:$src/examples.cpp" > "$tmp/examples.cpp"
(cd "$tmp" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
~~~

~~~text
invalidAccepted=0 rangeRejected=1 click=17000/17000 history=32767/32767
overlapRejected=1 held=1 staleRejected=1 packet=-810,0 failed=0
click 12000 history -6000 -6000 range rejected 1
disjoint rejected 1 reuse blocked 1 recycled 0 stale rejected 1 input 9000
short input 600 -600 old tail 0
Tracks pinned 4000 flip 8000
Rhythm pinned 4000 flip 8000
~~~

Host functional evidence only. Repeat wrap, delayed retirement and failure replay on desktop, WASM, Pi, mobile, RP2040 and RP2350. Physical DMA visibility and deadlines remain unqualified. Tracks and Rhythm demonstrate identical storage lifetime. Retain long assets through last use and verify missing flips, sustained independent lanes, stale releases and Tracks chord polyphony in V08.
