# miniMIDI v2 · Contract Design Labs

**Coordinator entry point.** Read this first. This campaign defines the production-oriented contracts before implementing more modules. The completed R204–R284 research reports are evidence, not requirements imposed by their prototype implementations.

| Stage | Work |
| --- | --- |
| Design D01–D12 | 12 contracts in strict order; one Architect and two independent reviewers, two review passes |
| Validation V01–V08 | Eight focused experiments against the finalized contracts, not a complete firmware |
| Total | 84 design assignments + 8 validation assignments = 92 ledger rounds |

[Detailed plan](PLAN.md) · [Workflow, roles and handoffs](WORKFLOW.md) · [Machine-readable round graph](rounds.json) · [Registration helper](register.py) · [Evidence gate](gate.py) · [Contract deliverable template](TEMPLATE.md)

## Objective and governing decisions

Make the planner simple by making modules uniform, and make runtime execution simple and cheap. **Simplicity is a requirement.** Every public field, interface, variant and runtime operation needs a concrete reason. Keep the existing five software and five HAL families, 32-frame PB jobs, bounded RR/callable entries, prepared offline configuration/linking, SRAM-only baseline PB path, native shared code and independent contexts. Prefer direct shared buffers, deterministic local order, and simple time-window handoffs to compulsory leases. Use asynchronous HAL/DMA range transfers rather than per-cell polling. Evaluate Lua-only suspension/resumption and native 4-bit SD as bounded options; neither is an established physical capability. See [architecture](../../firmware/architecture/README.md), [timing](../../firmware/architecture/08-module-execution-and-timing.md) and [package catalogue](../../firmware/inventory/07-binary-module-plan.md). When the agreed refinements differ from existing lab interfaces, the refinements guide the design. Explicitly flag any proposed architectural change for Jill.

## Coordinator: prepare the three persistent seats

1. Reconcile this commit and the current primary Labs checkout without losing local work. Read the [shared queue rules](../orchestration/rounds/README.md), [watchdog precedent](../orchestration/rounds/PARITY-WATCH.md), [firmware queue handoffs](../orchestration/rounds/FIRMWARE.md) and [environment](../environment/README.md). Check active claims, stopped campaigns, bench permissions and current seat mappings.
2. Prepare three dedicated linked worktrees and persistent Codex seats, named `contract-architect`, `planner-reviewer`, `runtime-reviewer`. Suggested paths are `/workspace/labs/<role>` with distinct `labs/<role>` branches in the existing clone. Verify each seat is idle and mapped to its actual checkout. These are design roles, not three new full lab applications. Reuse an appropriate existing private session only if its role and isolation are explicit. Do not invent ports, change network access, reset branches or create unrelated agents. Keep seat/thread IDs, host paths and dispatcher state private.
3. Generate and inspect the candidate primary queue using [register.py](register.py). Adopt it under the existing coordination rules, preserving R32 last, every prior ID, active claim and unrelated brief. Run the existing ledger tests and the included registration test. Use one ledger; do not create a second runs log.
4. Configure the existing local watchdog mechanism for this campaign only as described in [WORKFLOW.md](WORKFLOW.md#watchdog-and-dispatch). The coordinator owns dispatch; the watchdog wakes it. Scope the allowlist to the registered design IDs and subsequently authorized validation IDs. Do not restart a previous stopped watcher.
5. On Jill's explicit authorization, dispatch D01 draft. Run each Architect stage and the two independent review pairs in the exact graph order. Verify pinned handoffs with the gate. Publish each finalized contract to a read-only documentation area in Labs. The next design starts only after the previous contract's final artifact and hosted page are verified. No general production implementation.
6. After D12, report the approved contracts and unresolved qualifications. Dispatch V01–V08 only within Jill's authorization and the graph; physical access requires separate actual resource and equipment clearance. Stop at any unresolved material contract issue, user pause or campaign stop.

## Register against the actual primary plan

From the primary checkout, with dispatch paused and no plan editor racing:

```sh
python3 labs/contract-design/register.py --output /tmp/minimidi-contract-candidate
python3 labs/contract-design/test_registration.py
```

The helper creates candidate PLAN.md, MAP.md and registration.json; it never edits the live queue, claims a round or writes the ledger. It allocates actual R IDs after the largest registered ID, or recognizes an already fully registered unchanged campaign. Inspect the diff, verify the recorded source-plan digest still matches, then install the candidate PLAN.md and MAP.md together during the coordinated plan edit. Save the mapping in the private campaign handoff. Run `python3 labs/orchestration/rounds/test_rounds.py` and inspect status/choices before dispatch. Do not overwrite concurrent plan edits. If the live plan or owner/resources differ, reconcile first; do not assume public main is the live host.

The [gate](gate.py) checks accepted handoff commits against the matching completed claim and mandatory stage inputs. It records local acceptance evidence, not a new job state. Use it before dispatch and after checking a completed deliverable. A ledger done is not equivalent to a qualified contract or working provider.

## Deliverables visible to Jill

Every D round closes with a documented, standalone C++ header, usage and worked examples, source/evidence references, a compact rationale and acknowledged trade-offs. The final header is the normative artifact; explanatory HTML is derived from that exact revision. Publish one coherent read-only Contract Design documentation index, with a page per finalized contract, embedded exact header text and copy/download link. See [template and publication checks](TEMPLATE.md). Do not require hardware, UF2s, a new full runtime or an authenticated-control endpoint for a design round. Host publication is performed and verified by the coordinator/Architect on the actual Labs environment.

**Status of this repository preparation:** proposed briefs, graph and helpers. No new agents, live registrations, claims, watchdog processes, physical reservations or published final contracts have been created by these files. The coordinator performs those actions on the Labs host. The original source reports and previous campaign remain intact.
