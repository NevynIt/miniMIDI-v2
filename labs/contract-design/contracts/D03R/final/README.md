# D03R · Processing jobs and voice slots

[Standalone player](player.html) · [Header](contract.hpp) · [Consumer](examples.cpp) · [Build and verify](CHECKS.md) · [Decisions](DECISIONS.md) · [Coverage](coverage.csv)

Press **Play** with three slots, then select one. The same ordered attacks arrive at each pulse. With one slot the final note replaces the two lower notes. Switch back to hear the chord. The preview uses synthetic phase increments, not concert MIDI tuning.

Use one `minimidi::processing::Job<P>` per instance. Code and read-only tables can serve many instances. Each job owns a small copy of its setup, its processor state and one active flag. The optional `Voices<N>` tracks occupied slots and their relative age. The processor supplies the sound and decides who may take a slot.

## Define the provider

Include `contract.hpp` in C++17. Keep D01 and D02 in sibling final folders as shown in [the build guide](CHECKS.md). Use this revision in its own build. The original D03 and D04 remain together in their approved build. This revision changes source declarations and removes the concrete processors they shared.

1. Give P a public `static constexpr Work work`. In order supply maximum voice lanes, PCM inputs, PCM outputs, MIDI inputs, MIDI outputs, `Entries::pb`, `Entries::rr` or `Entries::both`, and optionally the prepared rate in Hz (default 48000). One PCM port is one 32-sample D01 window. One MIDI port is one D02 window, including all its routes. RR alone has zero block ports. Portless PB is legal.
2. Define a small `P::Setup` and `static bool valid(const Setup&)`. Keep shared immutable tables and pinned arenas behind pointers. Put mutable counters and kernel contexts in P or in exclusively bound storage. Setup and P must value-initialize and assign without throwing. Reset any external mutable state before prepare. Validation is read-only.
3. For PB define `P::Ports` and `Result process(const Setup&, Block, const Ports&)`. Bind typed inputs as const views, exclusive destinations as writable views, parameters as a coherent snapshot. For RR define `Result step(const Setup&)`. Supply only selected methods. No exceptions, allocation, blocking, unbounded iteration or retained block views.
4. Instantiate a live aligned job. Check `prepare(setup)` while stopped. Invalid bindings or a second live prepare return invalid. On success P is fresh. Serialize all access including RR. Call `pb(block,ports)` once per admitted absolute block in plan order and `rr()` once per granted service turn. The owner checks sequence, placement, schema, aliases, rates, bounds and deadlines. Job checks active state and block range. It stores no previous block or port list.
5. Quiesce and call `stop()` before retirement or rebinding. It clears the setup and leaves state storage until reset. Old state, including destructors, must never dereference retired assets. Preserve pending note obligations outside anything that a reset can destroy.

| Result | Rule |
|---|---|
| ok (0) | Complete block including silence, or one completed step |
| idle (1) | RR only, no progress |
| invalid (2) | Reject before mutation. Correct or retire the binding |
| stopped (3) | No active job |
| fault (4) | Partial mutation possible. Job deactivates. Resolve notes, stop, reset resources and prepare afresh |

On **any unsuccessful PB**, suppress every use through retirement or call `discard` on each owned output before readers, transfers or clock advance, including delayed readers. PCM becomes zero and MIDI becomes logically empty. Repair other side effects separately. Never retry a partially rendered block. In-place writing requires final use of the original. Use separate storage for originals that must survive failure.

## Share a kernel

Keep N private mono contexts beside one optional `Voices<N>`. On each action ask `vacant()` for the first free index. If full, `oldest(predicate)` selects within a consumer-defined eligible set. Both return `none` (N) for no match. Resolve previous ownership, call `start(i)` and initialize the chosen context. A directed attack can name i directly. Rank zero means vacant or out of range. Ranks 1 through occupied count are oldest to newest. A release can keep the slot sounding and refresh its age with start without touching its kernel. Call `finish(i)` only when actually retired. Invalid start or absent finish returns false unchanged. Pass representable Count values and a pure bounded predicate. Pass a small predicate with reference captures where appropriate. oldest takes it by value.

A slot index or rank cannot identify an old note after reuse. Keep source, channel, key, pending strikes, pedal and tail policy in the consumer. Apply all tied events in D02 order before their sample, including stale releases. Walk the input once per batch. Do not copy events into each voice. A fixed-lane processor can omit the index altogether.

## Native modules

In one provider translation unit use a concrete job alias J and `MINIMIDI_JOB_V1(prefix,J,both)`, substituting pb or rr for a single entry. Mode must match work. Bind prefix_prepare, prefix_stop and selected prefix_pb or prefix_rr using Prepare, Stop, Process and Service. Calls use C linkage and fixed status numbers. Null required arguments return invalid and null stop does nothing. No runtime type check. The loader must match target ABI, object construction, size, alignment, setup and port layouts, exact build and entry set. Distinct prefixes per provider. The function signatures persist across revisions. Rebuild bindings and contexts. There is no binary layout promise for a C++ job.

## Follow the consumer

[examples.cpp](examples.cpp) wires the reusable processors in [support.hpp](support.hpp). Follow Solo and Trio through admission, a fourth attack, a stale release and a live release. Soften preserves event order, Blend combines PCM, Echo borrows its history and Polarity reports through service. The drum lane cuts its predecessor even when a flipped sample is unavailable. The independent Tracks chord keeps its own slots.

[listen.cpp](listen.cpp) uses the same Player template. It renders 3000 blocks into 96000 mono floats at 48 kHz. The [player](player.html) instantiates the embedded WASM module and copies the result to Web Audio for looping. The position follows the audio clock. Mute leaves time running. Stop disconnects playback and resets the indicator. The preview array and browser copy belong to audition only.
