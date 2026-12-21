# miniMIDI experiment queue

**Only Jill starts or resumes rounds.** She can ask the coordinator or tell a lab directly. Different ready rounds can run in parallel, each with one active claim and one owner. Finish or pause the requested work, report to Jill and stop. Labs stop at handback. Jill authorized the coordinator’s ten-minute watchdog on 20 December. Fill available slots on each check, aiming for three or four independent owners across the approved rounds. Four is the limit. R82–R85 share the reduced YD bench and run one at a time.

**The physical bench remains exclusive.** One owner at a time may use the multi-board bench and one the isolated RP2350. A combined setup reserves both. Other work can run offline. The primary ledger checks these reservations under the claim lock. Check the [bench handback](../../environment/BENCH.md) before any hardware work.

[Dependency map](MAP.md) · [Target boards](TARGET.md) · [Ordered briefs](PLAN.md) · [Sampler study](SAMPLER.md) · [Bench](../../environment/BENCH.md) · [Ownership](../../ORCHESTRATION.md#proposed-ownership)

## What Jill can say

| Request | Action |
|---|---|
| Show progress | Summarize active, completed and held work, the most recent result, and the next eligible choice with size and bench needs. Start nothing. |
| Start the next one | Take the first ready, feasible brief in plan order. Skip active, held and completed rounds. Explain any bypassed item. |
| Start R12 | Check prerequisites and claim R12 only. If already active, report its owner. |
| Start R10 and R12 | Check and claim each requested ID independently. Report any blocked IDs. |
| Put the sampler first | Reorder complete sections in the primary PLAN.md, preserving IDs and dependencies. Start nothing. |
| Pause here | Save a checkpoint for the requested round, release any bench assignment and mark that ID held. Clarify the ID if ambiguous. Resume only on Jill's explicit request for that ID. |
| I want to sleep | Immediately close the audio window. Stop acoustic output and mic capture, verify silence and hand back. Hold an unfinished acoustic trial. |

## Choosing a branch

To explore possible paths offline, run `python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py explore > rounds.html` in the checkout and open the result locally. The initial view shows R13. Choose any card to see what it requires and which rounds it helps. Preview finishing a round, then try another route with Undo or Reset. Append a fragment such as `#R09` to open a particular brief. The page uses the plan only and never reads or changes the live ledger.

The [map](MAP.md) lists required and optional handoffs in both directions. The [briefs](PLAN.md) explain what each optional result contributes. Only the rounds listed under **Requires** must be finished first. A pair of related experiments may inform each other in either order. The shared [RP2350 profile](TARGET.md) applies throughout.

After done or hold, offer up to four ready alternatives with sizes, hardware needs and a short reason. Lead with newly available work, then the remaining prerequisite for a related round, optional links and independent options. If few items remain, show what is left. Never reserve a suggestion. The first ready, feasible brief in plan order is still the default for “start the next one”. Jill can choose any ready ID.

```sh
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py choices
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py choices --after R13
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py show R14
```

The preview assumes the named result has been obtained. It leaves the ledger unchanged. For example, R13 opens R15, helps R12 and contributes to R14. R14 also needs R12. R17 needs both R13 and R16. After reordering or changing dependencies, regenerate the map from the primary checkout root with `python3 labs/orchestration/rounds/rounds.py map > labs/orchestration/rounds/MAP.md`.

## Coordination instructions

Use the same ledger for both routes. If Jill asks a lab directly, that owner claims the ID. If she asks the coordinator, the coordinator claims each requested ID, passes the ID and claim number to its owner, verifies receipt and ends its turn. The receiving owner checks the active claim and acknowledges it with a note. Never claim it a second time. If sessions cannot communicate directly, use the shared history and a single pasted assignment. A ledger entry does not wake a session.

1. Read the primary plan, status and history. Check Jill's latest directions, including permission for the physical rig. Use the first eligible item unless Jill chooses one. Size is comparative, never an estimate of tokens or quota. Respect any specific budget. Report actual allowance only if visible. When a budget runs out, leave a resumable hold.
2. Claim before implementation. If another claim wins the same ID, stop work on that ID. The claim number identifies this run and prevents stale completions. It is not a credential. Read the owner's lab guidance, relevant brief, prior handoffs and original sources. This assignment covers the selected follow-up only. Preserve unrelated work. For a new browser module use its own folder under labs and the browser acceptance test in the round. Defer host registration to a coordinated [active set change](../../environment/README.md#changing-the-active-set).
3. One owner does the work. Use previous owners' fixtures or read their code directly. Confirm the referenced revision exists in the working tree before relying on it. If it is on another branch, inspect it with git show or use an agreed integration commit. Avoid silently overwriting sibling work. Use test doubles for independent work and explicitly label them.
4. Address questions and interface decisions to the next owner in a note. Include the producing branch and commit, paths, units, timing, example input and expected result. The recipient reads history on its next authorized turn, checks the fixture and records any mismatch. If an answer is essential, hold and report it to Jill. No extra agents run to answer notes.
5. Verify the brief. Distinguish the model, browser, native and real board. For hardware, verify recoverable silent idle and record release first. Jill permits replacing assigned firmware without backup. Keep the reboot watchdog and serial BOOTSEL on unprobed boards. Preserve implementation, reproducible tests and decision notes in the owner's checkout. Follow local Git guidance. For this queue Jill requests publication on the experiment’s live lab page. Keep private materials local.
6. Close with done for a completed investigation, even a measured failure, or hold for missing evidence or interrupted work. Report the audible outcome, test and evidence, resource or timing limit, remaining question, and suggested next choice. Stop. Only Jill can start another round.

## Shared local ledger

All participants must use linked worktrees of **one** clone on the Labs host. **Always run the primary checkout's helper by absolute path.** Older lab branches may have a helper that tracks only one active claim and can misreport other active rounds. In Docker the primary checkout is normally `/workspace/miniMIDI-v2`. Elsewhere use the first worktree from `git worktree list`. Separate clones have independent records.

The helper reads the primary `PLAN.md` and uses its ignored `.runs.jsonl` file. The lock covers only the read, check and append. Notes, holds and completions apply to the matching ID and claim. Check `status` for every active ID, owner and claim. Back up the log separately for a host move. Keep durable results in lab files. Avoid keys, recordings, private camera frames and personal data in notes.

From any linked checkout, these commands only read state.

```sh
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py status
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py history
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py show R03
```

Only after Jill's start request, claim once. For example, a sequencer agent would run the following for R03 if Jill asked it directly.

```sh
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py start R03 sequencer-jill
```

Use the printed claim in place of CLAIM. A note keeps the round open. Choose exactly one final action, done or hold.

```sh
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py note R03 CLAIM "To R04 sequencer — see the jump trace in BRANCH COMMIT PATH. Offsets are audio frames."
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py done R03 CLAIM "RESULT · TEST · EVIDENCE · LIMIT · HANDOFF"
```

```sh
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py hold R03 CLAIM "BLOCKER · CHECKPOINT · HOW TO RESUME"
```

An abandoned claim stays active. Before recording a recovery hold, confirm the earlier session has stopped and handed back any bench it used. Starting a held ID creates a fresh claim. Keep completed IDs stable. Never delete the log to unblock work. Run `python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/test_rounds.py` to exercise the protocol in temporary repositories.

## Musical decisions from Jill

- **Jump means skip.** Execute only what falls at the destination and subsequently occurs. Leave controls, active programs, wiring and ringing state as they actually are until something changes them. No chasing missed state, compensating releases or implicit Panic. A jump and a deterministic offline replay are separate operations.
- **Let it be an instrument.** Preserve surprising feedback, collisions, odd timing and failed patches as visible experimental results. Give the player explicit recovery controls. Avoid adding automatic repairs to musical choices.
- **Native patches may come from SD.** Off-board compilation, replaceable modules and sacrificial experiments are in scope. A crash or lost disposable take can be an acceptable finding. The bench, other users' data, unrelated storage and the debug probe still have their own boundaries.
- **Samplers are instruments.** A native player may take MIDI and produce audio alongside a VM program. Lua can load it, the sequencer can select it and Patchbay can route it. The player need not run VM instructions.

## Temporary acoustic window

Jill authorized the assigned rig to use both microphones and speakers on **19 December 2026, Europe/Rome**, ending immediately when she says she wants to sleep or withdraws permission, and expiring at the end of that day. This is a dated instruction, never a standing permission. Relay any closure to the active operator immediately. Use a session that can receive Jill's stop instruction and keep tests short with automatic return to silence. If a separate session cannot establish whether the window is still open, stay silent there.

Follow the [bench handback](../../environment/BENCH.md), [audio wiring and load checks](../../probe-hub/docs/bench-build.md#microphones-and-speakers) and [camera procedure](../../environment/WEBCAM.md#verify-a-visible-output). The installed image is silent. The queue claim does not itself assign hardware or enable it. Follow the [low-level acoustic trial](../../environment/BENCH.md#acoustic-trial). The speaker ratings are unknown. Record only the short test responses locally for analysis. Keep the clips private and out of Git.
