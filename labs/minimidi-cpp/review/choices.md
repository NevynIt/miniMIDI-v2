# Windows decisions for the two design discussions

A delay needs to read an earlier sound while another job prepares a later one. Both jobs need to agree on which block they mean, what a sample represents and when storage can change hands. Those needs survive a redesign. Today's particular numbers and method signatures are binding for existing callers, but the examples alone cannot make them permanent requirements.

Read **need** as a property to preserve for the cited use. **Current** describes the accepted contract, including rules enforced only by callers. **Choice** identifies policy Jill can reopen and the cost of doing so. No option below has been adopted.

Line numbers marked W refer to [windows.hpp](../include/minimidi/windows.hpp). Consumer paths start at the pilot root. Historical evidence comes from the miniMIDI Contract Design team, including the independent consumer, planner and runtime work in [D01 decisions](../../contract-design/web/D01/DECISIONS.md) and the [V01 direct shared windows experiment](../../contract-design/web/V01/index.html), especially its downloadable README. Pins and replay instructions are in [B02 evidence](../evidence/B02.md).

## Discussion 1 — What does a window promise, and who chooses the arithmetic?

### Sharing and responsibility

**Need.** Two ordered taps must hear the same edit when they read after it. An already captured value must survive later edits. D01 examples.cpp lines 12–40 under examples/D01 and V01's 12000 to −6000 trace demonstrate both. The listening consumer primes history, writes at +2 and reads up to 720 blocks back (examples/D01/listen.cpp lines 26–52).

**Current.** W28–39, 54–68 and 91–105 give one owner checked access to shared, mutable past, present and future. Resolve once per job per port. Job order determines visibility. The owner chooses when to advance. The track does no scheduling, sample conversion or mixing on access. Pcm separately offers an optional mixing operation.

**Choice.** Keep direct views for ordered jobs, or introduce snapshots for readers that need an earlier version. A copied PCM block costs 64 bytes per retained copy plus copy work. A FIFO alone loses editable history. Counted leases add bookkeeping to local taps (D01 planning discussion of R207). V01 supports ordered access, without establishing safe parallel mutation. Decide which readers need isolation before requiring any of these costs.

### Sample representation and boundaries

**Need.** Writers, readers and adapters must agree on layout, scale and the point where conversion occurs. **Current.** W7–21 stores 32 mono signed 16-bit samples in 64 bytes. Zero means silence. Callers must check indices 0–31. The header specifies neither fractional bits nor a universal gain convention. The pluck consumer computes in double, writes scaled integers and divides by 32768.f for float playback (listen.cpp lines 12–21, 45–52). That conversion maps −32768 to −1 and +32767 to just below +1. It is evidence for one adapter.

**Choice.** Keep integer storage and convert at explicit boundaries, or choose a whole-build float32 profile. With 32 frames, four-byte samples take 128 bytes per block and double payload traffic for the same number of whole-block copies. Eight slots grow from 512 to 1024 bytes per channel, excluding track state. The 1024-slot delay grows from 64 to 128 KiB. Wider internal mixing with integer storage instead adds temporary space and a conversion pass. Specify scale, rounding, out-of-range and nonfinite handling before comparing outputs. A profile change crosses processing.hpp lines 6–23, the W21 size assertion, adapters and all linked consumers. Mixing differently configured definitions across translation units risks incompatible layouts. Ask B03 for v1 evidence and measured build costs. Neither width proves a timing advantage.

### Addition and clipping

**Need.** Repeated mixing needs predictable overflow behavior. **Current.** W15–19 widens to signed 32 bits before adding two signed 16-bit values. The sum lies in [−65536, 65534]. Each add clamps before storing. Raw sample writes bypass this helper. starter/main.cpp lines 9–18 expects 24000 + 12000 to yield 32767. That test cannot distinguish clipping after each addition from clipping once at output.

**Choice.** Starting at 24000, add 12000 then −12000. Today's intermediate 32767 leaves 20767. Reverse the additions and the result is 24000. Accumulating both contributions widely and clipping once also gives 24000. Decide whether patch order should have this audible consequence and whether the operation belongs to Pcm, the mixer or an explicit caller policy. Removing the helper breaks current calls. A separate signed 32-bit accumulator costs 128 bytes for 32 frames if materialized, needs a bound on gain and fan-in, and delays conversion until a defined reader boundary. Float alone leaves the clipping decision open.

**Record before continuing.** Agree on what the track owns, who can observe intermediate edits, frames per interval, sample units and representation, mixing order, conversion points and whether profiles can interoperate. If unresolved, carry separate byte budgets into discussion 2.

## Discussion 2 — How does time move, and when may memory be reused?

### Clock and movement

**Need.** Audio and events must agree on the same instant across catch-up. **Current.** W23–26, 82–90 and 109–120 use a 64-bit absolute block within one performance. Frames divide by 32. MIDI scheduling splits frame >> 5 and frame & 31 (midi.hpp lines 119–126). Work defaults to 48000 frames/s (processing.hpp lines 19–23). At that rate a block lasts 2/3 ms. V01's older eight-slot, 1 ms comparison tests positions, not USB timing.

**Choice.** Today start and target may reach last_block − Future inclusive. A prepared track accepts the same target without clearing and rejects reverse movement. Repeating advance(8) stays at 8. A delta interpretation would move twice and silently change existing callers. Absolute targets suit missed clock updates. A distinct relative operation requires guarding the remaining range before addition. Seek needs a decision about retained overlap, silence versus refill, event replay and in-flight work. Changing frame count also changes MIDI offsets, timing, delay depth and the clock limit. Give B04 these dependencies before naming any replacement.

### Geometry and storage

**Need.** A logical interval must remain distinct from all other live intervals. **Current.** W33–68 and 78–89 bind one exclusive live caller array once. Window must be trivial and copy assignable, occupy a multiple of 64 bytes and become empty under value initialization. The last condition is semantic. Size does not ensure 64-byte address alignment. listen.cpp line 28 requests alignment separately. MidiWindow occupies 256 bytes (midi.hpp lines 115–116). The generic track also serves events.

Slots is a nonzero power of two at most INT32_MAX, hence at most 2³⁰ by those checks alone. Actual memory may impose far smaller limits. Future runs from zero to Slots − 1. History equals Slots − 1 − Future. With eight slots and two future blocks, offsets −5 through +2 are valid. At current block 8, −5 selects block 3. Offset +3 would alias its physical cell and is rejected before masking. At startup negative positions can hold silent padding or intentional pre-roll. A single slot permits only the current block.

**Choice.** Budget Slots × sizeof(Window) per array plus separate owner state. Increasing lookahead at fixed depth takes history away. Arbitrary depths can save padding but require new wrap and distance calculations, including negative pre-roll. Dynamic geometry adds runtime validation and state. Relaxing the size multiple could save space for small formats but requires checking each transfer adapter. The mask depends on slot count, not byte alignment. Neither D01 nor the consumer demonstrates a universal hardware alignment requirement.

### Clearing and missed work

**Need.** Recycled data must never play as a new block. **Current.** W82–89 and 109–120 clear all slots at preparation, then only newly exposed slots on advance. A successful jump clears min(target − current, Slots) windows, preserving overlap. Eight PCM slots cost at most 512 payload bytes of assignments per jump. This is a logical volume, not a bus measurement. A busy conflict is checked before any clearing or clock update. examples/D01/examples.cpp lines 43–76 exercise the blocked advance and full turn.

**Choice.** Eager typed clearing makes an untouched slot immediately readable. Generation tags could defer writes but add metadata and checks, including how to supply silence to a reader or initialize a partial edit. A byte fill would need proof for every supported empty representation. A full overwrite can avoid a preclear only where every field is guaranteed. D01 leaves worst-case clearing time open. Measure catch-up under target load before promising a deadline.

### Transfers and retirement

**Need.** An external reader must see stable data. A writer must publish a complete replacement before use. **Current.** W28, 91–105 and 123–176 allow one outstanding transfer even across disjoint cells. End local views before submission or movement. A borrow permits fresh local reads but blocks edits to its cell. A receive blocks both, leaves old contents in place and requires all logical fields, including silent padding for short audio. Use edit for overlays. Null data means submit nothing. Check setup and bounds, retire pending work and consider serial exhaustion before retrying. Serial numbers never wrap.

The owner synchronizes publication and return outside Track. Cancellation still requires confirmed cessation of access. Echo the original ticket. Acceptance checks active state, owner address and sequence. A matching failed receive empties the cell. A matching failed borrow preserves it. A stale, duplicate or foreign completion changes nothing. Never release current work on a rejected return. Keep storage reserved through retirement and drain duplicate callbacks before address reuse. See documentation/windows.cpp lines 43–64 and examples/D01/examples.cpp lines 53–98. The lesson assertions demonstrate outcomes. They cannot handle a live device failure.

For block 8 with five history slots, current 13 still exposes it at −5. Target 14 needs its cell. Retire before that reuse, the next submission or conflicting use, whichever comes first. If late, skip dependent work, retain the reservation, complete after confirmed retirement and retry against a fresh clock. Invalid targets require correction instead of waiting. V01 models synchronized return on a host. A ticket supplies no device barrier or cache maintenance.

**Choice.** Keep one reservation and budget separate staging for overlap, or track several reservations with per-transfer identity, conflict checks and cancellation state. Staging costs space and possibly a copy. Multiple reservations complicate every jump and seek. hal.hpp lines 8–13 already separate channels and directions. Recheck service and return deadlines for each before claiming concurrency is necessary.

## Handoff to the editor and coordinator

1. Settle responsibility and numeric policy with B01 and B03. Use the three-term sum above to expose the difference between storage width and clipping order. Words and arithmetic suffice.
2. Feed frame count and sample width into clock mapping and storage budgets. Choose history and lead time before computing retirement deadlines. Resolve overlap, clearing and pending work before settling movement names with B04. Reuse the pilot's blocked-advance lesson to ask why 13 works and 14 fails in the eight-slot example. Keep the numbers here separate from the lesson's own clock.
3. Record unresolved alternatives explicitly. Any accepted change needs a coordinated caller, header, documentation and package revision with replay and rollback. Preserve original evidence. No decision here changes the current contract.
