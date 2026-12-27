# D04 · Callable libraries · refinement

[Header](contract.hpp) · [Examples](examples.cpp) · [Evidence and coverage](../v1/analysis.md) · [Review decisions](responses.md)

A synchronous call runs on its caller’s budget. A deferred request also has a bounded call cost, but its service and result can come later. Use direct symbols for known providers and inline small primitives. Only a selected replaceable service needs a prepared function pointer. No service base class, automatic job, mandatory callback or per-sample queue check.

Inputs are [D01](../../D01/final/contract.hpp) at 52edc411c59def4a91b763007897953d77e2560d and [D03](../../D03/final/contract.hpp) at 97419a954cade4b9f8aa5806aba9b61fa43fff51. No predecessor change. D05 can use this convention directly for its typed ranges and device completion details.

## Response and visibility

```text
Caller       submit ── busy / invalid → nothing granted
                └──── pending → keep identity and loan
Service                          take → finish → publish
Caller       later collect ── pending → retain
                         └── done / failed → consume once
```

Submit and collect are different typed operations. On submit only pending writes a new ticket. On collection only done supplies usable payload. Failed closes accepted work without usable data. A provider with partial external effects must also report extent and reason on terminal failure. A stale ticket returns invalid and cannot retire newer work. Until terminal collection, even a physically completed transfer can still own capacity. No duplicate finish, generation wrap into outstanding identities or automatic resubmission.

Bind each ticket to its queue and submitting owner. Route tickets carry session because replies may cross rebind. Catalog tickets use only a checked slot and generation because the owner drains and excludes stale references before reuse across sessions. Route, catalog and write tickets are never interchangeable. A single pinned request can instead carry identity by its storage lifetime. Use static request and completion storage. Serialize submitters or give them distinct queues. Publish whole descriptors and results under D01. In the cross-core case the service acquires the request, ends all device and CPU use, then releases the result for caller acquisition. Do not lose the old drain owner on session change. A matching old completion can retire its own loan even when no longer eligible to publish into live state. Without retirement quarantine the storage and fault dependent reuse.

**Failure at collection.** A 2048-byte write can fail after 512 bytes were accepted. Before releasing the cell, copy the removal reason and accepted prefix to the caller. If the device cannot say how much took effect, use UINT32_MAX outside the legal range. Neither case proves durability. Reconcile against storage before any retry. Failed reads expose no bytes. Invalid and pending leave report and ownership untouched. Order slot reuse after collection under D01.

## Direct work

* **Parameter.** The owner sets a nonnegative Q15 gain to 16384 (0.5) before taking the block snapshot. A negative value returns invalid without mutation. A getter reads one prepared cell. Later local writes win in scheduled order. Freeze the selected value during a render. Publish multiword banks as one coherent revision across cores. Use a modulation lane or timed actions for changes inside the block.
* **PCM.** Convert exactly 32 signed mono PCM16 samples in a disjoint 64-byte lane to 128 bytes of Q31. Multiply the widened value by 65536. The extrema map to −2147483648 and 2147418112. No rounding or saturation needed. Reject bad extents or overlap at binding. No runtime length, format switch or fallible return on this proved path.
* **Inclusive cost.** Assume 40 cycles of local work, eight for one getter, and two conversions each costing 12 fixed plus 32 × 4 cycles including helper work. Total 328 cycles, counted once in the calling PB job. At 48 kHz and 150 MHz the whole core interval is 100000 cycles. These numbers illustrate accounting only. Charge the worst executed path including failures, stack at peak nesting, actual dispatch, publication and interference without counting the same work twice.

## Work that completes later

**Route change.** A control owner requests prepared choice 2 against revision 7 after block 100’s snapshot. Submit returns pending. A check before application returns pending and the old graph remains active. At the next eligible boundary the owner rechecks revision and session, applies both prepared cable changes together and publishes revision 8 before the new job snapshot. Only then can collection return done with 8. A competing edit that advanced the revision first yields failed for the stale accepted request. No synthetic MIDI cleanup on a cable cut. The example allows one boundary decision per block. It needs no separate scheduler slot.

**Asset lookup and saturation.** A serialized RR caller submits asset 101 in catalog revision 4. In a separate two-cell FIFO example, this and a second lookup occupy both cells. A third submit returns busy without consuming a ticket or taking a loan. Keep the prior selection. Retry only on a later eligible turn if still relevant. Each service turn checks one prepared index entry for one queued request. After verification, the first lookup returns metadata (revision 4, slot 2, 1600 frames). Collect once and free request capacity. The next occupant of slot 0 uses generation 2. Old generation 1 cannot collect it. The metadata is copied, not a sample loan. Pin and verify the referenced asset independently before safe activation. A missing ID completes failed and leaves the previous selection intact.

**Progress bound.** Each submit or check makes one bounded admission or identity decision. Assume two accepted lookups just after block 0, each requiring one useful FIFO service including publication within two blocks of eligibility. The worker can pass a completed but uncollected cell. Reserve up to two checks per observation turn, one for each live ticket including obsolete work, with at most three blocks between checks per ticket.

| Case | First result | Second result | Latest observation |
|---|---|---|---|
| Independent completion cells | Published by 2, observed by 5 | Published by 4 | Block 7 |
| Collection gates next service | Published by 2, observed by 5 | Eligible at 5, published by 7 | Block 10 |

A single FIFO check at 2 before service, then at 5 and 8, can leave the second result until 8. It fails the three-block per-ticket premise. Budget admission delay on busy, media access, PCM readiness and retirement separately. No bound follows from depth or nominal RR cadence alone.

## Coupled work

Before dependent mutation prove aggregate capacity and exclusive access through commit. Two sends cannot both claim one remaining cell. Refuse before either escapes. For a mixed render even one required TX grant must stay private until all coupled work succeeds. A fault just before commit exposes no grant. On success release the reserved descriptors together as the final commit. A cancellation just afterwards drains each grant once and reports actual effects. A single admission boundary cannot guarantee atomic external effects. For the two-cable edit use one provider operation with coherent revision publication. Reject unsupported atomic requirements.

For separate completions, collecting A consumes its ticket even if B is pending. Keep A’s copied result or pinned range private through the join. On B failure suppress dependent publication, reconcile effects and retire A safely. Never recollect A. Early independent work needs its own surviving drain owner. Busy can mean a successful RR step retaining intent. Never forward a library code as D03 status. Unexpected failure after dependent mutation faults the group without replay.

## Circuit Tracks and Circuit Rhythm

Both use the same prepared slot binding. The validated source map alone identifies an intentionally empty slot before lookup. For a required ID, pending keeps the request live. Failure cannot establish absence. Resolve catalog identities, chains, seeded choices and sample ranges before processing. At 48 kHz and 120 BPM the synthetic R200 lane A hits at 0, 3000 and 7000 frames, repeated 12000 frames later. At block 218 offset 24 apply due automation and the flip before rendering frame 7000. Budget coupled cuts, explicit choke partners and attacks together.

| Prepared case | At the affected sample |
|---|---|
| Hit with a validated ready range | Cut the old lane voice and start the replacement from pinned storage. |
| Known missing flipped slot | The prepared empty binding deliberately cuts to silence. No lookup or retry. |
| Slot planned but service late | Report a miss, use safe silence for this hit and reject stale playback. Keep old storage isolated until retirement. |
| Required ID lookup failed | Reject preparation, preserve the current selection and never install an empty binding. |
| Lookup queue full during preparation | Busy leaves the binding unchanged. Defer activation or reject an unprovable deadline. Never reinterpret busy as a missing slot. |

At the flip the old voice renders 24 frames and the replacement or silence occupies eight. Pin both required ranges through last use. A non-null planned pointer alone cannot prove readiness. Use the existing D01 publication at the block boundary. Preserve lane B for all 24000 frames, protect replacements from stale releases and keep Tracks chords polyphonic. The 32-sample conversion example does not require converting a whole new lane at every hit. Budget any prepared conversion outside the sample loop.

Keep unrestricted operation intact. Preserve original bytes, assets and unknown fields. Before restricted export show unsupported, approximated and discarded features and require explicit choice to write a separate copy. Parsing, conversion of files and unbounded lookup belong outside real-time processing. V08 owns replay. No device equivalence claimed.

## Checks and exclusions

C++17 syntax and assertions passed with GCC 12.2, Clang 14 and Arm GNU 12.2.1 using the pinned sibling headers.

```sh
c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp
clang++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp
arm-none-eabi-g++ -mcpu=cortex-m0plus -mthumb -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp
arm-none-eabi-g++ -mcpu=cortex-m33 -mthumb -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp
```

No provider, queue implementation, HAL descriptor ABI, file parser, script runtime or scheduler. No linking, execution or timing qualification.
