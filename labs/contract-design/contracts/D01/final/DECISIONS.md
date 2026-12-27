# D01 · Decisions and provenance

No earlier contract dependency. Header and examples unchanged from the approved refinement. README edits update status and navigation only. No architectural changes.

| Stage | Commit | Outcome |
|---|---|---|
| Draft | 9668f6966bf89be7f8bc916d41e0e541aa1c6490 | ready |
| Planner 1 | 95d225f3089b3d321f90c5fa358677583353cbf7 | changes |
| Runtime 1 | d338ebb6b1755c61fe03f01cda41b8f1cbf105cb | changes |
| Refinement | e28a92f0565c6e8da0e147ee8da7e889154853a6 | ready |
| Planner 2 | a048fb0f0e38127d93e15767902372f55fc8a838 | approve |
| Runtime 2 | 87c9c3917cfb81cd7632817865e663bd848fad83 | approve |

Both first reviews pin the root draft. The refinement consumes both, and both approvals pin that refinement. See [evidence matrix](../v1/analysis.md) and [point-by-point responses](../v2/responses.md).

## Planner decisions

Bound every reader and writer before masking. One region shares geometry, layout and empty semantics. Padding and clock exhaustion are owner concerns. Prove constant facts offline and check only changing ownership facts at handoff. Timed identity protects delivery across wrap. A unique outstanding untimed request avoids a synthetic clock.

## Runtime decisions

Freeze from publication through retirement by the first conflicting access. For failed direct receive, retire then restore empty before exposure. Stage when edits must survive rejection. One mono staging block costs 64 bytes plus a copy on success. Direct success requires no payload copy.

Both drafts expose zero types or fields and one constexpr expression. R207's whole-track gate is unnecessary for cooperative local access. Share a prepared base and mask, borrow the job snapshot and evaluate the slot once per contiguous run. One mono reset per ordinary advance costs 96000 bytes/s at 48 kHz. Budget catch-up and clear helpers separately. These are source estimates. DMA coherence and timing remain open.
