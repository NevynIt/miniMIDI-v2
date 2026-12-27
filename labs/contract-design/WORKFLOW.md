# Contract design workflow

[Coordinator entry](README.md) · [Contract goals and experiments](PLAN.md) · [Deliverable template](TEMPLATE.md)

From D03 final onward apply the [Circuit compatibility assessment](PLAN.md#circuit-compatibility). Include relevant Tracks and Rhythm cases in remaining drafts, reviews and final explanations. Record a short rationale where unaffected. Preserve approved semantics and review isolation. V08 includes the required offline Circuit replay.

## Three permanent roles

| Owner / seat | Responsibility | Must not do |
| --- | --- | --- |
| contract-architect | Research, first proposal, refinement, final product; carry coherence across all 12 contracts | Implement a production module, self-approve instead of receiving independent reviews, silently alter approved earlier contracts |
| planner-reviewer | Simplify the planner by making contracts uniform, reducing variants/fields/dependencies and admission special cases | Add speculative abstractions; optimize a single provider at the expense of shared contract coherence |
| runtime-reviewer | Simplify the runtime: minimize cycles, RAM/code, copies, indirection, synchronization, waits, per-entry overhead and hidden helpers | Treat a prototype's costs as intrinsic; push unnecessary complexity into the planner without a concrete reason |

The coordinator checks the process and usable evidence; it is not a fourth contract author or reviewer. Same Architect across every draft, refinement and final. Same two reviewers throughout. The two reviewers have separate worktrees and write independent reports. The Architect is the only writer of draft/refined/final headers. Reviewers propose explicit deletions/replacements, not concurrent edits to those headers.

## Exact two-pass cycle

```mermaid
flowchart TD
  A[Architect: research and draft v1] --> P1[Planner reviewer: pass 1]
  A --> R1[Runtime reviewer: pass 1]
  P1 --> B[Architect: refine v2]
  R1 --> B
  B --> P2[Planner reviewer: pass 2]
  B --> R2[Runtime reviewer: pass 2]
  P2 --> F[Architect: finalize]
  R2 --> F
  F --> G[Coordinator: verify header, examples and hosted page]
  G --> N[Next contract]
```

Seven independently claimed assignments per contract, one owner per ledger round. D01 finishes before D02 starts, and so on through D12. Additional technical dependencies are explicit. Within each review pass both reviewers receive the same immutable proposal commit, work in parallel if slots permit, and do not read each other's review until both reports are submitted. For pass 2 both can read the prior reviews and the Architect's response, but not the other new report. The coordinator releases a stage only when the predecessors' artifacts are verified and accepted. It can defer one parallel reviewer if their seat is unavailable; never bypass the join. Do not start the next contract during reviews.

### Architect's first pass: research before proposing

This is substantive design research, not a quick wrapper around a previous lab header. Begin with the current architecture and the complete 57-unit / 90-capability inventory. Map which capabilities, real use cases, physical targets, virtual targets and prior experiments touch the contract. Read the relevant source code, ADRs, README results and trace/measurement files from miniMIDI v1 and v2, including R204–R284 and applicable earlier rounds. Inspect all relevant cases, including apparently contradictory experiments and negative results; the links in PLAN.md are starting points, not a closed list. Do not mechanically reread unrelated files for every D. Carry forward already pinned research across contracts and document what was reviewed, reused, or deliberately not applicable.

Where online access is available, research established examples and primary documentation relevant to this contract: real implementations, official standards/datasheets/SDKs, C++ memory model, embedded audio systems, DMA, interpreters, linking and other designs as appropriate. Record links, pinned revisions or access dates, licenses/provenance if borrowing code, what is reusable, and concrete differences from miniMIDI. If access is blocked, record it and continue with local evidence. External designs are inspiration; **miniMIDI's decided behavior and architecture are primary**. Do not import a large framework merely because it exists, claim unverified compatibility or treat a reference as a benchmark of our system.

Publish an evidence matrix in v1/analysis.md: use case, affected units, existing evidence and limits, what the contract must support, and candidate simpler approaches. Compare two plausible options only when a real trade-off exists. Label a statement as agreed requirement, observed result, proposal or unqualified assumption. Identify prototype constraints to discard (e.g. the R269 19-turn fixture, arbitrary MIDI capacities, mandatory leases). The header itself is the minimal proposed interface, not a comprehensive survey. Use a short rationale and worked examples to make it inspectable by Jill.

### Independent first reviews

Each reviewer checks the v1 source and use-case matrix against their role. Look for an equivalent smaller contract before proposing additions. For every objection state: relevant use case/requirement, exact declaration or operation, change/removal, planner and runtime consequences, evidence/assumption, severity. Do not invent hypothetical edge cases or demand generic protections for unsupported uses. A real failure that threatens stated semantics or hard-real-time admission is material. An alternative implementation or preference is not automatically a blocker.

Planner review specifically considers: number of public variants, capacity/format consistency, configuration fields, dependency closure, static validation and whether all selected modules compose without per-provider special cases. Runtime review specifically considers: code and data footprint, state per instance, inclusive work, number of copies and calls, pointer resolution, atomic/IRQ/DMA costs, memory placement, waits and hot-path operations. Use actual measurements only when the exact evidence supports them; otherwise estimate and label the estimate. Both reviewers may challenge cost shifted to the other side. Neither can veto established requirements merely to make their own metric smaller.

### Refinement and independent second reviews

Architect reads both first reports, reconciles conflicts, records an explicit accept/reject/defer response per material point and produces v2. Remove unnecessary elements; if retaining one, name the concrete use case that needs it. Prefer one uniform contract with static parameters over many formats and branches. If the cheaper runtime needs a planner choice, prefer a simple deterministic compile-time decision. If simplification would change an agreed musical behavior, raise that decision rather than hiding it.

Each second reviewer independently examines the same v2 and the responses. Use the same role criteria and verify that the intended uses remain covered. Return `approve` or `block` for material issues. Minor suggestions may accompany approval. Do not restart a broad speculative review. Two review passes are the limit by default.

### Finalization

With both pass-2 approvals, the Architect publishes final header and docs. Final API/semantics must match the reviewed v2; editorial clarification and documented nonsemantic corrections are fine. If a substantial new change, unresolved disagreement or material blocker remains, stop and present the concrete choice to Jill. No fake consensus, silent third cycle or automatic re-opening of earlier contracts. Jill may explicitly authorize a narrowly scoped additional review/revision; preserve prior commits and round IDs. An approved design is not physical timing qualification. The experimental rounds verify it.

## Shared acceptance criteria

Simplicity is explicit: each contract must demonstrate the smallest set of types, functions, fields and modes that covers the agreed use cases. Explain why retained variants are necessary. Compare before/after counts of public types/entries/fields, mandatory configuration choices and runtime cost drivers (copies, synchronization, per-block/per-sample operations and per-instance storage) where meaningful. Do not impose arbitrary numerical API-size quotas or add bookkeeping to meet a score. A small readable header and concrete examples matter more than a generic framework.

No production driver, full firmware, broad refactor, benchmark campaign, hardware access or UF2 build in D rounds. Compile-check C++ declarations and minimal examples, static_assert layout/size where the contract needs it, and perform small conceptual/trace checks where useful. No implementation except minimal illustrative inline expressions or standalone examples. Separate functional contract decisions from experimental assumptions and actual physical results. Keep docs clear, short enough to inspect, and self-contained at each final page; deeper research stays in the supporting notes.

## Handoffs and gates

Each task's artifact folder and required files are listed in rounds.json. Store stage-specific files under `labs/contract-design/contracts/Dxx/` (v1, reviews/planner-1, reviews/runtime-1, v2, reviews/planner-2, reviews/runtime-2, final) or `experiments/Vxx/`. Each owner commits in its own linked worktree, preserving others' work. Coordinator passes a verified Git commit and exact artifact path; agents may read with git show or a scoped non-destructive integration, not a reset. If needed, copy reviewed documents into the Architect's final publication with attribution; the original reviewer commits remain pinned. Use distinct files, not shared writable headers. Keep stage artifacts immutable after handoff; any correction gets an explicit new revision and reassessment.

Every stage folder contains handoff.json, plus its required files. Minimum form (values here are illustrative, not actual commits):

```json
{
  "stage": "D01-planner-1",
  "outcome": "changes",
  "inputs": {
    "D01-draft": "<exact full accepted Git commit SHA>"
  }
}
```

For each declared mandatory predecessor, include its design-stage ID and full accepted commit SHA. A root draft has empty inputs. Valid outcomes: draft/refine `ready`; first reviews `approve` or `changes`; second reviews `approve` or `block`; final `approved`; validation `pass`, `negative`, or `partial`. A completed negative investigation is evidence, not permission to consume a failing provider. Gate refuses progression through a blocked second review or failed/partial required validation provider. A held round has no accepted handoff until explicitly resumed and completed. Never mark done with missing required files. A reviewer who finds a material issue in the second pass should complete the independent report with block (not pretend to approve); the coordinator escalates and stops that design.

On the primary checkout use the current helper:

```sh
python3 labs/contract-design/gate.py check R_ID
python3 labs/contract-design/gate.py accept R_ID FULL_COMMIT "verified artifact, scope and checks"
```

Check emits the accepted input pins for an assignment. The coordinator verifies the actual content, reviewed proposal hashes/inputs, outcome, and acceptance criteria before calling accept. Final acceptance includes checking both approved review reports, no semantic drift from v2, compile-check results and actual published HTML/links; the helper checks file existence and provenance, not engineering judgment. Accept records the matching completed claim, commit, scope and outcome in the ignored local review directory alongside the existing ledger (analogous to firmware_gate). It does not claim work. Pass the exact accepted pins, stage brief, artifact folder and claim number to the seat. The agent acknowledges with note, commits its deliverables, reports the commit/path/outcome in done or a resumable blocker in hold, then stops. No stale claim or double start.

## Watchdog and dispatch

Use the existing primary ledger and local watchdog pattern, not a second scheduler or remote automation. The public repo does not contain current private owner/thread mappings or live state. Coordinator inspects the actual local watcher and existing stopped campaigns, provisions the three role seats, creates a scoped campaign allowlist from registration.json, and configures the watchdog to wake only the coordinator on handoff and bounded periodic fallback, as in PARITY-WATCH.md. Watchdog never claims, approves or directly starts owners. Keep its process, owner mappings, thread IDs and stop state local. Use a separate `CONTRACT-DESIGN-STOP` stop sentinel for this campaign; never remove a previous campaign's STOP or resume held work without authority.

Dispatch algorithm:

1. On wake, inspect current directions, stop sentinel, primary status --json, history and actual seat status. If stopped, report and exit without dispatch.
2. Verify completed campaign stages and call gate accept only for actual checked deliverables. If a review blocked or a handoff is invalid, report and stop that chain; do not substitute a done flag. Never auto-resume a hold. Check authorization and availability for V equipment rounds separately.
3. Select only ready authorized IDs from the new campaign. Enforce strict D sequence plus dependency joins. At most two reviewer claims in a pair, one Architect at a time; never start the next D before final acceptance. The ordinary global four regular claim limit and exclusive hardware rules still apply. Reuse existing worktrees; a busy owner or unrelated claim is not overridden.
4. Call gate check for actual prerequisite pins; claim once via the primary rounds.py start, then send the exact claimed ID, claim, task ID, inputs, output paths and scope to the correct verified seat using the existing local session dispatch mechanism. Wait for acknowledgment via history, not blind duplicate messages. Claim races or stale sessions require fresh status checks. Do not make up a thread ID or assume a ledger record wakes an agent.
5. When a stage ends, the watcher wakes the coordinator. Verify it and advance only within Jill's authorization. Stop at D12 if experimental execution was not delegated; do not enter physical rounds without explicit equipment scope. If no eligible work can progress, report the concrete blocker and stop the watcher. Keep the existing hardware and firmware watchers independent.

Example agent assignment (replace placeholders using the actual claim, do not send this literal):

> Jill authorizes this contract-design stage. You own R_ID / claim CLAIM, task Dxx-STAGE, in your dedicated ROLE worktree. Read labs/contract-design/README.md, WORKFLOW.md, PLAN.md and the matching rounds.json entry, plus the exact accepted input commits listed in INPUTS. Verify the claim, acknowledge once, respect your role and independent-review isolation. Produce only the specified stage artifacts and handoff.json, commit locally, record done or hold with evidence, then stop. Design only, no hardware or firmware implementation.

All D rounds are offline. Read-only research may use the web under the environment's access policy. Agents commit locally, no unapproved push, no hardware, no private artifacts in public documentation. Follow existing Labs index and host-access rules when publishing. For V rounds, preserve provider ownership, actual equipment reservation, tested revision and digital replay checks. On a negative V result, identify which contract assumption failed and propose a targeted review rather than silently making a new interface.
