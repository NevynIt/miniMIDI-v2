# miniMIDI v2 — Firmware research rounds: coordinator handoff

**Start here.** This is the coordination entry point for the modular firmware research programme. It is not a new lab environment, an active claim, or an instruction to start work merely by reading this page.

The objective is to obtain independently tested, reusable components and explicit limits before assembling the final firmware. The programme covers **57 development units / 90 logical capabilities through 81 proposed experiments**: 57 primary targets, 7 foundation splits, 5 HAL contracts, 9 physical qualifications and 3 small integration gates. There are 71 offline rounds and 10 conditional hardware rounds.

## Inputs

| File | Use |
| --- | --- |
| [Detailed round plan](miniMIDI_v2_lab_rounds_plan.md) | Authoritative proposed scope, prerequisites, reuse leads, acceptance and handoffs for all 81 experiments |
| [Structured plan (JSON)](miniMIDI_v2_lab_rounds.json) | Import into a planning tool; stable FW IDs, requires/helpful edges, owners, resources, waves and acceptance |
| [Interactive explorer](miniMIDI_v2_lab_rounds_explorer.html) | Download and open locally in a browser to inspect dependencies and preview completion. It does not read or modify the live ledger. |
| [Current firmware architecture](../../firmware/architecture/README.md) | Current design baseline |
| [Module execution and timing](../../firmware/architecture/08-module-execution-and-timing.md) | Binding, SRAM, PB/RR/Callable, core allocation, budgets and qualification |
| [Binary module plan](../../firmware/inventory/07-binary-module-plan.md) | Primary ownership of the 90 capabilities and essential/optimal runtime dependencies |
| [Queue operating rules](../orchestration/rounds/README.md) | Authority, claims, concurrency, reservations and handoff rules |
| [Lab agent guidance](../AGENTS.md) | Existing lab responsibilities and verification requirements |

The three plan artifacts are the original files prepared against architecture commit `3a51b7210ce367162545fa09c0f0e715133535c8`. Reconcile any subsequent architecture changes before importing. The `FW-*` IDs are design-plan identifiers, not claimable round IDs.

## Coordinator workflow

1. **Reconcile before assigning.** On the primary Labs checkout, inspect the current branch, active plan, generated map, status and history using the existing helper. Inspect the actual available owners and bench reservations. The published plan does not know the local ignored ledger or current hardware availability. Do not stop or modify unrelated active work.
2. **Reuse existing evidence.** Compare each proposed round against previous results and unfinished rounds. Reuse an existing handoff only if it meets the new contract, has an identifiable tested commit and passes the relevant acceptance cases. Old functional results are not automatically timing qualifications. A completed investigation with a negative result is not a qualified provider. Record substitutions, remaining gaps and any narrower experiment rather than running work twice.
3. **Translate into the shared queue.** Maintain a durable FW-ID to R-ID crosswalk. Reuse a suitable existing R ID only when the scope really matches; otherwise allocate collision-free R IDs from the current plan. Do not assume a particular next number. Preserve existing IDs, active claims, ordering of unrelated work and the final R32 brief. Translate mandatory edges to the single `Requires` line and optional edges to one `Helpful` line; do not make old evidence or optional integration features mandatory prerequisites. For each new brief use the current parser's heading format, owner, size, a valid `Resources` line and one explicit acceptance/handoff. Choose an actual supported reservation for conditional hardware work; leave that round unstarted until assigned equipment is available.
4. **Validate the proposed queue.** Verify the 57 primary targets, all mapped prerequisites, no duplicate IDs, no cycles and no offline-to-hardware mandatory dependencies. Check actual provider compatibility in addition to the ledger's done status. Regenerate MAP.md with the existing helper and run its tests. Record which proposed investigations have been reused, deferred or registered. Do not edit the ignored runs ledger manually. No new server, branch-wide release or hardware provisioning is implied.
5. **Start only with Jill's authorization.** Once authorized, claim only the selected ready round(s) through the existing helper and give each owner the actual R ID and claim number, source pin, required handoffs, deliverables and acceptance criteria. One owner per claim. Confirm receipt; do not claim a second time. Respect the current parallelism and exclusive reservations (currently up to four regular rounds plus the dedicated standalone PiZero slot); the actual ledger and bench instructions take precedence. A plan or status request alone starts nothing.
6. **Close and advance.** Require the producing commit/path, reusable source/interface, reproducible tests/golden fixtures, relevant footprint/timing evidence, scope, limitations and outcome. Record done for a completed investigation, even a measured failure, or hold with a resumable blocker. Verify the needed handoff before starting a dependent round. Offer ready alternatives and proceed only within Jill's explicit delegation; otherwise stop and report.

Use the current primary checkout and helper, not a stale lab branch's copy. For example, on the Labs host:

```sh
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py status
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py history
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py choices
```

After an authorized queue edit, regenerate the dependency map and test the queue from the primary checkout:

```sh
python3 labs/orchestration/rounds/rounds.py map > labs/orchestration/rounds/MAP.md
python3 labs/orchestration/rounds/test_rounds.py
```

## Initial execution sequence

Start with **FW-T05 — minimal experiment contract and deterministic test runner** (suggested owner: Probe Hub). Keep this deliberately small: versioned headers, 32-frame clock, dummy PB/RR/Callable entries, golden trace comparator and result template. Do not turn the fixture into an entire firmware framework.

When its acceptance and handoff are verified, the recommended first parallel wave is:

| Proposed round | Suggested owner | Output |
| --- | --- | --- |
| FW-E02-MEM | audio-buffers | Shared arenas and circular buffer contract |
| FW-T02 | dsp-vm | Native compilation and package metadata |
| FW-T01 | stack-boot | Configuration compiler/schema |
| FW-HAL-COMM | usb-descriptors | Communication stream contract |

These are alternatives subject to live ownership, prerequisite and authorization checks, not pre-reserved assignments. FW-E02-CLOCK, FW-HAL-CONTROL, FW-HAL-PIXEL and FW-E08 provide additional ready work. There is no global wave barrier; the JSON requires graph determines individual eligibility. Next prioritize scheduler, asynchronous queues, offline linker, target-code audit, prepared loader, one synth, one binding library, one panel and prefetch. Keep optional work optional and isolate physical qualification from ordinary PC-first development.

## Engineering expectations

- A round investigates one declared architectural or behavioral question. Reuse previous implementations and preserve licenses; publish a reusable provider, not a second monolithic player.
- Use the common contracts and native PC fixtures first, then WASM and relevant cross-build/emulation. Use actual implementation code for visual demonstrations. Record explicit workload bounds and transitive SRAM placement for PB entries; bounded synchronous return for callable and RR steps.
- Separate a measured execution maximum, emulator instruction count and a justified WCET bound. Do not admit an unqualified strict real-time configuration. Keep actual hardware tests in their separately assigned rounds.
- Keep speakers and microphones off for ordinary digital tests. Follow the [bench rules](../environment/BENCH.md) and existing lab ownership. The shared orchestration rules remain in force.

**Handoff status:** publishing this document and the three artifacts does not register rounds in PLAN.md, claim them, start sessions, modify firmware or authorize hardware use. The coordinator performs reconciliation and queue integration as the next authorized action.

### Suggested message from Jill to the coordinator

> Read `labs/firmware-rounds/README.md` and the linked plan. Reconcile all 81 proposed rounds against the current Labs queue and reusable results. Organize the work, allocate stable R IDs and check dependencies and resources without disturbing existing assignments. I authorize the planning and queue integration and the first eligible FW-T05 investigation; report its verified handoff and propose the next ready parallel rounds for my approval. Keep the work modular and PC-first, with hardware tests separately authorized.
