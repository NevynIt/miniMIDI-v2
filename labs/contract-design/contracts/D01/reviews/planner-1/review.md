# D01 planner review 1 — changes requested

The click, shared history and reuse boundary work directly. Keep the API shape. Close two material gaps in the public transfer contract before admission.

## 1. Define successful input coverage (material)

In the draft example, receive(2) targets a freshly cleared slot and writes just sample 11. A capture adapter repeating that operation over populated history gets a different result. By inspection begin does no clearing and complete(ticket,true) exposes every untouched old frame. A short packet could replay the previous take. The header leaves the adapter guessing whether it owns replacement or overlay.

Specify receive as whole-window replacement. Require every logical field valid before success, including silent tail for short audio and valid counts for events. Reject or pad incomplete input at the adapter. Use edit for deliberate overlays. Add an example receiving into nonzero history with a short input and verify the tail. This gives the planner one producer rule across HAL and virtual sources, no length field and no unconditional extra clear. Budget any padding at the endpoint.

## 2. State the actual admission and retirement boundary beside begin/complete (material)

The header says one owner and synchronized retirement. It omits the track-wide single outstanding limit, including disjoint slots, and the lifetime of ticket identity. A reader holding block 8 at 9 prevents a second submission for 9 even though local reads there work. Increasing N cannot fix that conflict. A reconstructed Track at the same address also restarts serial numbering. An old first ticket can match the new first transfer. The README's callback drain is essential.

Document these rules on the public calls. Null data means no transfer. For each track prove retirement before the next submission, before conflicting local access and before advancing to borrowed block + history + 1. Require receive completion before first read. Include service delay and return publication in that proof. Reject overlapping plans offline and test a second disjoint borrow returning null. No spin or automatic extra buffers. On a miss skip affected work and reconcile the absolute clock after retirement. Require synchronized publication both ways, confirmed device quiescence and draining duplicate callbacks before address reuse. State that complete returns ticket acceptance even when success is false. These edits need no new fields or PB operations. R219 and R278 in the matrix support endpoint-specific lead, with no universal safe latency established.

## Composition and cost

* Keep one Track template. Slots and Future are independent choices, history derived. Keep geometry in owner wiring and show a provider taking const Pcm& from read after a null check. Otherwise every N,F pair can become another provider signature. Expose slots and future as static constants alongside history for generic plan checks without repeating template arguments (minor). No per-reader cursor, stereo variant or runtime format tag.
* Five instance fields suffice. Base and now locate data, busy identifies the protected slot, receiving distinguishes shared read from exclusive input and serial rejects duplicates. Ticket owner distinguishes rings. Keep the two const-correct transfer directions. For purely local rings the unused state costs RAM, but splitting the type adds configuration and code variants without a demonstrated budget failure. Count 512 bytes plus one descriptor for this mono case, twice for planar stereo. Budget one 64-byte clear per ordinary step and up to 512 on catch-up, plus failed input clearing. These are logical byte counts, no cycle claims.
* Compile-time checks cover power of two, horizon, extent through array binding and window shape. Triviality cannot prove empty semantics. Require each format to test Window{} as empty. Preparation catches invalid start, not overlapping arrays or device alignment. Check exclusive extent, actual target alignment, bank and SRAM reachability offline. Keep static tables and scratch as typed arrays. Keep R269-style bulk staging outside rotating PB tracks. No allocator, lease, SDK or predecessor dependency needed.
* Tracks drums and Rhythm can share the same lifetime rule. Retain immutable generations across sustained voices and transfers. The two example labels exercise identical storage calls only. Replay R200 lane A flips including missing replacement, lane B sustain and independent Tracks synth chords in V08. Repeat wrap, delayed completion and failed input on PC/WASM, Pi/mobile and RP2040/RP2350 before claiming parity. No hardware, transport timing or musical cut policy qualified here.

## Reproduction

From the review directory in this checkout, GCC 12.2.0, C++17 standard headers only. I ran the independent client before opening the demo or analysis and reran after making checks independent of NDEBUG. Both programs exited zero.

~~~sh
pin=c742d54533ab58a74031e717c9111e87f3d06916
src=labs/contract-design/contracts/D01/v1
tmp=$(mktemp -d)
git show "$pin:$src/contract.hpp" > "$tmp/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$tmp" client.cpp -o "$tmp/client"
"$tmp/client"
git show "$pin:$src/examples.cpp" > "$tmp/examples.cpp"
(cd "$tmp" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
~~~

~~~text
badAccepted=0 outsideRejected=1 click=12000/12000 history=8000/8000 held=1 staleAccepted=0 failedInput=0
click 12000 history -6000 -6000 range rejected 1
reuse blocked 1 recycled 0 stale rejected 1 input 9000
Tracks pinned 4000 flip 8000
Rhythm pinned 4000 flip 8000
~~~

The client rejects start last_block−1 with two future slots. At block 7, −7 would alias the scheduled +1 click after masking. At 13 the simulated device still sees 8000 and advance to 14 fails intact. After retirement block 16 reuses slot zero. The duplicate fails while the replacement is hidden and failed input clears 900 to silence.
