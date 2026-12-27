# D11 · Browser and PC configuration

Run [assess](contract.hpp) offline against one explicit allocation per node. A browser can compile the same C++17 code to WASM that a native CLI uses. The result is a first diagnostic or a positive evidence grade. **Only a verified physical grade for every selected node and the complete deployment permits strict admission.** The [checks](acceptance.md) demonstrate functional replay only. See [coverage and rationale](DECISIONS.md).

## Start with one decision

1. Edit a project against a versioned board and memory profile. Save the source even when it fails. Invalidate the candidate, preview and export on every edit. Keep the running performance separate.
2. Normalize, resolve, allocate and link outside the target. Build a planning::Node with borrowed arrays and an independent planning::Build for the resulting immutable selection. Obtain planning::Evidence from a trusted catalogue. Use namespace minimidi::planning. Never copy a qualification flag from the project.
3. Call assess(node, selected, evidence). Check issue first. On failure select the indicated source row, explain the constraint and show both conflicting owners where possible. Do not retry with fewer voices, smaller history, a slower rate or another board without an explicit edit.
4. For issue == Issue::none and grade == Grade::replay enable only labeled offline preview and replay export. Grade::physical requires independently qualified evidence. Unsupported, missing or mismatched evidence cannot start playback through this path. Reject the entire candidate if any required check fails.

## From editable files to a node

These are semantic records. File codecs, text parsing, target-specific compilation and evidence issuance are outside the header. Require explicit format versions, unique fields and IDs, integer values in range before conversion and known resource types. Reject duplicates before normal JSON object construction. Preserve unknown imported content separately. Use the same normalized order on both hosts. Default to the single declared compatible variant, one private state per job owner and fixed assignments. Ambiguity requires a choice.

| Input | Required projection |
|---|---|
| Project | Node names, selected board, roots, instances, port routes, data versions, asset generations, clock and sample rate, 32 frames, explicit voice and event policy, ordered jobs and core assignment |
| Board and memory | Node role and target key, bootstrap reservations, physical bank bases, alias map, capacities, allowed muxes, lanes and interfaces, core clocks, kernel ABI and bus limits |
| Catalogue | D10 variant and import closure, entry schemas, resources, D03R work dimensions, D04R operation and call bounds, D05–07 service and readiness requirements |
| Linked candidate | Exact placements, content digests, activation groups, schedule, bounded operating envelope and capability checks including all conditional paths |
| Evidence store | Independently reviewed identity, target-specific audit, assumptions, emulator support, calibration, unresolved gaps and grade |

Select roots and expand all providers. Intern unique names and schema IDs, then run D10 catalogue checks through assess. Validate D10 activation groups and each Pool::fits separately before publication. Link all immutable addresses offline. Retain one source map per node from each index or ID to the original record. Rows borrows actual C arrays or a pointer and a 32-bit count. Use {} for an absent list. All arrays and nested views must be valid and immutable during assessment. No pointers cross the file or WASM boundary.

### Allocate once

Resources are disjoint address or slot spaces. Normalize aliases first. One exclusive space per GPIO namespace, bus controller family, DMA engine, PIO state machine bank or instruction store. A shared bus has one controller owner. Claim its pins and hardware once. Clients depend on that provider and charge bus time. Encode holes, forbidden pins and resident allocations as prior claims. Check function selection, electrical compatibility, coupled lanes and hardware limits against the board before projection.

Each memory resource denotes one internal SRAM bank or external region including flash or PSRAM. Count in bytes relative to an aligned bank base. Claim half-open ranges by zero-based resource index, offset, nonzero size and power-of-two alignment. Verify absolute alignment too. Round residences to contiguous D10 units of 2048 bytes and arena objects to 64-byte cells. Do wide arithmetic before narrowing. A claim is a reservation, never a second claim on its parent. Flatten suballocations or retain a separately checked submap. Place fixed claims first. If automatic placement is offered, show the selected offsets and validate the same explicit projection. No live compaction.

Use one claim for shared code or immutable tables and charge every private context, stack, heap, queue, history, staging peak and alignment gap. Each Job lists indices of every reachable memory claim, including transitive helpers, literals, stack and possibly selected views. Entries may reference the same shared claim. Mutable access still needs ownership and schedule proof. PB requires internal SRAM throughout. A service can use external memory only with a bounded path. A memory list never grants access to arbitrary places.

### Declare the peak

Use a nonzero owner ID per state identity. For every fixed dimension supply one Demand per owner and field with the **aggregate simultaneous peak** and the enforced capacity in the same units. Include channels, voices, loop iterations, call multiplicities, MIDI windows, transfers, queue depth, service throughput and scratch. Reject incomplete or duplicate dimension declarations at normalization. A zero capacity admits only zero work. Check sums and products before projecting. For D02 count releases, fan-in, repeats and carried obligations at each final sink. A window holds 51 events. A particular linked kernel may admit fewer. Check each constraint independently. Never split one sink into multiple demands to hide excess.

Connections pair a source and destination port ID with exactly matching nonzero schema IDs. Give each direction its own namespace. Schema identity includes representation, rate, size, layout, timing and mutability. Fan-out is allowed. Each destination has one writer. Model merges or conversion explicitly. Check port existence, required connections, producer order, valid delayed feedback, D01 retirement and D08 allowed route alternatives upstream. native::check covers symbol identity only.

### Charge time per core

Use Budget in CPU cycles with period from D06 at the selected rate. Reserve pb, rr, service (mandatory HAL, IRQ and contention) and margin (dispatch, clock uncertainty, publication and guard). Zero costs require explicit justification. Use measured clocks and checked sums. Job rows filter by core in declaration order. The same owner can have one block and one turn on one core. Reject aliases hidden behind different IDs. Each block executes every PB job and at most one round-robin turn. Sum PB limits and compare each turn to the RR reserve. Empty cores may be reserved. A purely callable library needs no scheduled job.

For each Job use an inclusive cycle bound for its exact maximum workload. Verify every finite loop bound and indirect target set in linked code. Fold D04R Bound::including from leaves with worst multiplicities and checked path and profile identity. Count each call even when code storage is shared. Reject overflow, unbounded recursion, blocking dependencies and unknown edges. A link cycle alone does not imply recursion.

Deadline.job indexes an RR job that must progress. For one required turn the minimum lead in frames is (all turns on its core + total deferred blocks per rotation + one completion block) × 32 + delayFrames. Include jitter, device wait and transport in delayFrames. Frozen slots still count. Account for extra turns or pipeline stages explicitly before projection. Demand sustained throughput and prove the maximum deferrals under the selected operating assumptions. A dispatch alone cannot establish progress. D07 owns readiness, pinned generations and page retirement. Recheck the bound with D06 List::fitsLead and bind the actual tables with Core::prepare before activation.

When moving a job, recompute service deadlines for every owner on **both the old and new cores**. Recheck the whole node even if both CPU budgets still fit. A service that stayed put can be the first failure. With one allowed deferral and three frames of extra delay, adding a second turn raises its minimum lead from 99 to 131 frames. At 130, highlight the affected deadline and its job. At 131, require fresh profile evidence even if the image bytes are unchanged.

## Reading a refusal

The report survives the input arrays. Retain the matching source map and revision until the diagnostic is dismissed. Discard delayed results from older revisions. Bound list sizes and total references before assessment. For example, 10,000 disjoint claims need 49,995,000 pair comparisons. Reject excessive input explicitly without truncating it.

All row numbers start at zero. Use issue to select the table. The first failing pass wins. Fix and reassess the complete selection.

| Issue | What to display |
|---|---|
| malformed, catalogue | Broken list, rate or missing cores, or D10 detail and the selected module catalogue |
| resource, range, overlap | Resource row or claim row. For overlap show the earlier claim at other and the conflicting interval |
| workload, format | Demand row with field in other and requested versus capacity, or connection row with port IDs and schemas |
| job, memory | Job row and invalid binding or repeated owner, or reachable claim index in other |
| period, block, turn | Core row for total period, otherwise job row and core in other. Display reserves and cumulative PB or required turn cost |
| lead | Deadline row with job index in other. Show required and supplied frames |
| stale, unsupported | Selected digest and profile versus evidence, emulator coverage and missing qualification from the evidence store |

## Evidence and output

Build.image is the 32 raw SHA-256 bytes of the exact selected image artifact, or of a canonical bundle manifest binding every constituent by length and digest. Reject all zero. Build.profile is a nonzero collision-free registry handle shared with the proof lookup for the complete normalized selection. Freeze this record before assessment. Recompute the digest from the actual artifact and re-intern the entire configuration on edit. Include board and memory revision, kernel, compiler flags, clocks, linked maps, workloads, jobs, transitive calls, service assumptions, numeric policy and interference. Never recycle a handle while evidence can reference it. Persist the full canonical record and remap by equality when reopening. Comparing two caller-provided numbers alone cannot detect mutation.

The checker consumes trusted projections. It cannot infer missing jobs, bindings or claims, inspect machine code, authenticate a grade, bind an arbitrary mutable Node to its registry record or establish physical readiness. Keep the registry and evidence outside editable data. Fail closed if a path is unsupported by the selected emulator. A separate compatible host build may get its own replay record. An instruction count is neither cycles nor a universal worst case. Physical evidence additionally requires reviewed conservative bounds calibrated under matched clocks, bank conflicts, competing cores, DMA and IRQ bursts, linked helpers, maximum workload, failure paths and guard assumptions. No physical profile ships here.

The editor retains graph source, board references, reports and a reproducible build record. The target receives only the verified per-node D10 image and load operations, resource bindings, pinned assets, D06 schedule, readiness gates, counters and coordinated start identity. A replay bundle cannot be sent as an approved deployment. Verify all nodes and inter-node transport separately before deployment. Installation leaves the current selection unchanged. Quiesce before replacement and publish only after every activation and required device succeeds. On failure keep the old performance if intact, otherwise remain stopped and recover explicitly.

## Restricted interchange

Keep unrestricted projects authoritative. Tracks and Rhythm use the same modules with distinct capability tables. Preserve original bytes, archive paths, unknown fields and referenced assets alongside the edit overlay. Before writing any restricted copy, enumerate every unsupported, approximated and discarded feature by source path, original value, proposed representation and audible consequence. Block impossible writes. Require explicit consent bound to the exact edit revision, target profile, report and proposed separate output. Invalidate consent on any change. Never overwrite the original. File adapters own this operation. No format switch or consent bit belongs in the runtime.

## Hear the effect of a second cue

Open [the player](player.html) and press Play. Compare One cue at 104 frames with Two cues at 136 frames. Listen to beat three. Its peak doubles while the other beats stay the same. Now select Two cues at 104 frames. The extra turn needs 32 more frames, so the preview stops. Compact also fails because pin 2 is occupied. Select a valid plan to enable Play again.

The [WASM client](listen.cpp) uses [the shared projection](support.hpp) to check the plan before rendering. The [kernel](kernel.cpp) generates the two voices. The player turns tactile strength into an audible accent, loops 96,000 mono samples at 48 kHz and follows the audio clock. No actuator runs. Mute preserves position. Stop resets the phrase.

Use localhost or a secure browser context with Web Crypto. The page embeds the module and works offline in the tested Chromium build. Its fixed digest checks local consistency only. The page and digest arrive together. Real deployment requires independent evidence. For editable native cases see [examples.cpp](examples.cpp) and [build instructions](CHECKS.md).
