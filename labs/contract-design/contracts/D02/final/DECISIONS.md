# D02 · Approved decisions

The planner at 9a64315df929a474e89486ca062cdd25a98d9660 and runtime reviewer at 8e0e297d96ed13b9ff2abbdb15e4f7250e53cac9 both approved refinement 31ab6d399ca225104d53f08119a983a84c0dc913. Neither requested further changes. Header and examples match that revision byte for byte. README changes are limited to status and navigation.

Both approvals cover producer reservations, ordered delivery, bounded progress, detach cleanup and partial byte grants. The shared 47-event layout and optional local timing require no service API. Physical qualification remains open.

## First review record

Planner e3fb008484da94ccfd48f54b59665a9230f9c94b and runtime fe872f1b6b7d699332ea2af94633262bbd56ca8e both requested changes to ba611d6f0599183ee632da5f083e55439eab5556. That draft pins D01-final 52edc411c59def4a91b763007897953d77e2560d. All findings accepted within the existing architecture. See [evidence](../v1/analysis.md). Costs are source estimates.

## Shared simplification and planner advisory

Retain two aggregates, six fields, one capacity and zero service entries. Two units fit only 31 records with count. The 32-event score workload is a proposal distinct from R243 mixed cues. Four-byte records keep multiplex order and identity. Resolve singleton port zero and fixed D01 lifetime offline. Only replaceable endpoints need generation checks, shared where directions detach together. No second layout, group tag or per-event timestamp.

## Planner P1 and runtime 3 · Producer transactions

Accepted together. Reserve coupled outputs through first refusal or retention, then commit input, output and release map together. The 16-into-15 and split examples show why no downstream reader can infer grouping. Guarantee downstream service or reserve the whole input window. Reject reconstruction. Static bounds avoid recursive calls and rollback copies. Charge bounded counting and emission passes or prepared scratch for state-dependent expansion. Retaining 16 timed events costs 64 payload bytes plus 16 offsets and queue state unless pinned through the last reader.

## Planner P2 · Ordering and offset storage

Accept direct ordered concatenation including ties. Otherwise budget separate source retention and one scheduled merge, including future deposits. No insertion under readers. A timed 32+15 merge needs at most 46 head comparisons and 47 record and offset writes. Bind timing once. Eight unrestricted slots need 1536 bytes plus 376 offset bytes rounded to 384, total 1920. Recycle only count. No offsets allocated for an implicit-zero region.

## Planner P3 and runtime 1 · Progress and timing

Require bounded backlog, service gaps, deadlines and residual capacity for intact heads and following releases. Reject permanent 15-place service for 16. The delayed 31→0 example protects both FIFO and offset order. A guaranteed empty interval is sufficient when sink and deadline allow. Charge extra retention or reject conflicting newer work. No bypass or runtime sorting to repair impossible timing.

## Runtime 2 · Detach

Suppress revocable work through every queue and future deposit. Account for irrevocable grants before cleanup reaches each sink. Reserve separate paths before losing identity. Charge scans, expansion, downstream drain and wire gaps. Three versus 33 services for 129 individual messages depends on guaranteed 47 versus four places. Panic covers lost isolation. Cable cuts retain established semantics.

## Runtime cost and synchronization advisory

Validate counts before indexing and new records once per trust boundary. Borrowing a chord avoids 40 payload bytes copied per branch. Each reader still visits it. Two full sources cost up to 94 visits and three-way expansion could demand 282 outputs before fanout. Reject impossible strict projections offline. Charge validation, mapping, queue movement and release generation separately. Keep PB helpers, working queues, mappings and obligations in SRAM.

Use one outstanding contiguous grant per cursor so the producer and consumer can progress independently on disjoint ranges. Snapshot peer progress once per grant. Stop on short transfer. Budget up to two submissions and completions across wrap per servicing side, including IRQ, deferred work, barriers and cache maintenance. Bound raw MIDI ingress even when every packet is rejected.

## Checks and replay

GCC 12.2 C++17 syntax and assertions passed as documented in README. Independent host arithmetic counted 496 descending pairs among 1024 offset combinations. Unsigned occupancy matched at capacities 1,2,4,8,16,32,64 and 2³¹ for consumed totals 0, 2³²−1 and 2³²−4 and occupancy 0, 1, B−1 and B. These are illustrative checks only.

V03 should carry draft cases plus coupled refusal, reverse tie arrival, future deposits, delayed release, starvation, queued and granted detach with unrelated C4, stale session and partial wrap to Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3. Expect identical ordered actions or explicit refusal/fault, no old attack after cleanup or premature reuse. No linked performance, target fit or physical qualification.
