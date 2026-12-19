# Let the player choose sample alignment or minimum latency

A direct path and a path through another board can take different amounts of time to reach a mix. Let the player enable alignment at a mixing destination or keep minimum latency for live playing. Waiting for the longer path costs responsiveness on the shorter path.

[Q71–73](../../INTERVIEW.md#round-14--deadlines-and-alignment) leave automatic compensation open. The simplest comparison uses a fixed read offset on the faster path. For example, B 100 and C 102 stay 64 frames apart whether C takes 60 µs or 300 µs to prepare 102, provided it finishes in time.

Preserve the musical delay of an echo or an [explicit Patchbay Return](../../../orchestration/docs/adr/0003-patch-sources-to-sinks.md#leave-the-player-in-control-of-feedback). For example, compare the direct signal with the remote effect in bypass to isolate the extra travel time. With compensation enabled, a 200 ms echo should still repeat 200 ms after the aligned direct signal.

## How much history an aligned mix needs

Suppose A receives B’s slot 100 directly and also through C. C starts processing during 101. A wants to align the two versions as soon as C’s return is complete. A [size 0 ring](0002-preconfigure-track-windows.md#four-ring-sizes) retains four past slots with the working layout.

| [C prepares](0012-position-processor-windows.md#how-far-ahead-to-write) | C sends | A mixes during | Oldest slot on A’s short dry track | Can A still read B 100? |
|---|---|---|---|---|
| +1 | 102 | 103 | 99 | Yes |
| +2 | 103 | 104 | 100 | Yes, just |
| +3 | 104 | 105 | 101 | No |

In the last row, A has recycled the position of 100 for 108. A deliberate circular tap can still read that position. Aligning the two copies using track history requires at least five past slots on the direct path, so size 1 is the smallest of the four that fits. Listening to C alone has no such requirement.
