# D04 · Decisions and provenance

* Draft 485e0c0fcf4e5dc0ccc188689c5f4d724c990eac records the inventory, sources and alternatives in D04/v1/analysis.md. D03 and D01 final are direct predecessors. D03 brings D02. README.md pins all three headers.
* Planner 851476cea7b3db58be65424875685a74e123b7ae and runtime 54de7a891d93d1d661805bcdb9ba493cda96cc49 approved with suggestions about lifetime, recovery, storage and hot calls.
* Refinement 412304002da6ad085e61a57fb3d810debc75ef25 retained signatures, clarified shutdown and reduced copies. Rebuild consumers together for the changed private layout.
* Planner 4df69d9da726b2c007b96b6120affe74e8842375 and runtime b82df2ac4448c2bcec59fcb163df3fdf8e225c43 approved that revision. Final contract.hpp and examples.cpp match it byte for byte. The listening client is separate.

## Where the work runs

A direct scalar call costs the caller one bounded operation. The optional native entry only affects selected imports. A single prepared route index can switch several channels together. Validate plans offline, order writers before snapshot and keep remote revisions outside the local API. Dry skips a stateless gain. Effects with tails require a continuity policy.

The owner scans a small pool for free space and FIFO order. Completion is indexed and can reorder. This saves auxiliary index queues. Price each capacity and record layout separately. Grouping reply and sequence ahead of request and phase reduced two load slots from 72 to 56 bytes on desktop and 44 to 36 on Arm. Two owner tickets and two echoes bring the Arm subtotal to 84 bytes before candidates, transport and assets.

Poll preserves output on failure. Direct polling into a fresh atHit candidate saves a successful temporary copy. Errors clear the candidate, including stale tickets. A missed hit stays silent after the later drain. Retain the immutable generation until all voices and transfers retire. Ongoing prefetch needs a service owner and a measured delivery budget. No PB callback or scheduler slot is implied by a callable.
