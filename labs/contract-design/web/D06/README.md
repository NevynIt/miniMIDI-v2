# D06 · One cooperative schedule per core

[Header](contract.hpp) · [Conformance probes](acceptance.md) · [Decisions and coverage](DECISIONS.md) · [Build and play](CHECKS.md)

Include `contract.hpp` in C++17 and use `minimidi::timing`. Each core has two prepared lists. Run every block entry in order. Then, if its full cost fits and block work stayed within bounds, run one round-robin entry. A deferral keeps the same turn for next time.

## Bind while stopped

1. Prepare each processor, its immutable setup and mutable context. Keep D03R, D02 and D01 in the sibling final folders. D04R supplies optional call accounting and D05 the independent HAL paths. See dependency revisions in CHECKS.md and [commands](acceptance.md).
2. Bind a typed operation using `Entry::bind<&function>(owner, inclusiveCycles)`. For mutable owner type T use exactly `Result function(T&, Block) noexcept` or a T member taking Block by value or no arguments. Members may be const and may be lvalue-qualified. Bind inherited operations through their declaring type. The exact types prevent silent owner copies and preserve absolute D01 time above 2³² blocks. Both must be noexcept and return processing::Result. For service alone bind `Entry::bind<&JobType::rr>(job, cost)`. For PB use a function that resolves that block's typed ports once, calls job.pb and handles any failed output before later readers. The scheduler has no port registry. The entry is a local C++ binding. Resolve native imports before activation.
3. Put entries in stable arrays in their intended order. Use one Plan per core with fields in the table below. Supply an array name for a list or {} for none. One owner address may occur once in each list on the same core. Prepare the whole group with `Core::prepare(cores, plans, firstBlock)` using equal-length arrays. The default first block is zero.
4. Keep plans, lists, contexts and code live, at fixed addresses, through quiescence. Never pass temporary arrays. Preserve plan and entry values. A rejected prepare leaves old bindings intact. Prepare a different candidate plan before switching. Reprepare only when every core, IRQ path and affected consumer is quiescent.

| Plan fields in order | Offline rule |
|---|---|
| hz, rate | Positive cycle clock and actual frames per second. Same sample rate across the group. Check each provider rate separately |
| pb, rr | Reserved cycles. Sum all inclusive PB bounds. Use the maximum single RR step |
| service | Protect mandatory HAL, IRQ and residual contention costs through the end of the period |
| margin | Dispatch, timer, publication, drift allowance and guard |
| blocks, turns | Immutable PB and RR tables. No search across inactive entries |

The total reservation must fit `period(hz,rate)`, the floor of 32 × hz / rate. Zero means unsupported. At 144 MHz and 48 kHz the period is 96000 cycles. PB 54000, RR 18000, service 14000 and margin 6000 reserve 92000. The remaining 4000 are spare. Neither margin nor spare authorizes extra RR steps. These example numbers illustrate arithmetic only.

Preparation checks periods, rate agreement, totals, positive entry bounds, PB sum, RR maximum and duplicate owner addresses. The planner must independently verify actual profile, call graph, workload, buffer aliasing behind distinct owners, per-entry deadlines, clocks, memory and target resources. Bind checked D04R inclusive totals, never charge inlined helpers twice. A successful prepare alone cannot certify a schedule.

## Drive one tick

Call `cores[i].tick(block, elapsed)` once per release on its owning core. Use a nonthrowing callable returning exactly Cycles (uint32_t) since the **scheduled release**, including start lag. It must be monotonic within a tick. Extend short hardware counters and saturate at UINT32_MAX. Never present a wrapped reading. Use bounded reads. Brackets include any preemption inside them. Budget that interference once in the offline proof. The runtime gate conservatively protects the entire service and margin allowance even when some has already elapsed.

Unprepared, duplicate, skipped, reentrant or out-of-range calls return accepted false without advancing. This is a serialized interface. The running flag catches recursion, not a simultaneous data race. A valid tick advances exactly once even after a returning fault. Preserve the clock across misses. Quiesce and explicitly rebase after a lost release or epoch change. Never replay a partial block.

| Report | Interpretation and action |
|---|---|
| pbOver | At least one PB duration exceeded its own inclusive limit. Run remaining PB jobs. Defer RR even when the aggregate fits |
| deferred | A turn exists but PB overran, a provider failed or protected time would be invaded. Keep the cursor |
| turn, rr | Pointer to the invoked RR entry and its result. Null means no call. A returned idle, error or slow step still advances |
| rrOver | The granted step exceeded its declaration. Invalidate the affected timing assumption |
| failed | A PB result differed from ok or RR returned neither ok nor idle. Apply provider recovery. A stopped provider cannot publish valid data |
| late | The last clock sample exceeded the period. Equality fits. A deadline fault is independent of budget overrun |

Ensure the protected service actually runs. IRQ, autonomous DMA or a separately timed owner may have earlier deadlines. They do not depend on getting an RR turn. Measure total completion again after publication and external work against the original release. A late tail or missed mandatory deadline is a fault even if tick returned on time. Quarantine invalid output, provide a prepared fallback, reconcile note obligations and stop or recover according to the admitted policy. Do not silently drop later PB jobs to regain time.

A stuck entry never reaches the final clock read. Use an independently progressing supervisor to check per-core completion heartbeats and force the configured safe recovery. A timer polled by the stuck owner cannot do that. No watchdog driver, thread cancellation, work stealing, Lua interruption or automatic restart is included.

## Check service progress

Use `plan.turns.fitsLead(deferrals, delayFrames, leadFrames)` offline for a job needing one turn. Allow a full rotation, a bounded **total** of deferred blocks per rotation, one completion block and explicit extra queue, jitter and publication delay. Two entries, one deferral and three extra frames require 131 frames. Include every additional turn and transfer delay in the end-to-end plan. Unknown maximum deferrals or unbounded media latency cannot support a hard promise. Reserve dedicated service or pre-stage instead.

Where progress needs monitoring, construct Cadence(firstDue, maxGap) per obligation in absolute blocks. Call missed(block, progress) once at each boundary in order. Pass true only for the required progress by that boundary. Idle or a mere grant need not qualify. Success on the due block is timely. Missing it reports loss, and a later success reports lateness and rearms from that success. Zero gap is invalid. End or recreate the monitor when the obligation ends or its epoch changes. For sub-block HAL deadlines use a finer independent clock.

## Hear a missed turn

Open [the player](player.html) and press Play. A 48 kHz melody runs for four beats. At blocks 1498 and 1499 the service can arm a higher voice for block 1500. Select one slow block and the retry succeeds. Select two and the melody plays alone. Each slow call returns one modeled cycle over its bound. The block still finishes on time.

The Consumer Engineer's [C++ renderer](listen.cpp) uses the same Core and Cadence as the native checks. WebAssembly renders 96,000 mono float samples. Web Audio loops the buffer through a gain node. The display follows the audio clock. Floating-point synthesis here illustrates host playback. Device budgets need a separately qualified kernel.
