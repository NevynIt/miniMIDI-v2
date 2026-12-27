# D04 · Independent planner review 1

**Changes requested.** Reviewed the four v1 documents at D04-draft
`0583fbde3a13b8c92eaf299fa1d6474e680a0f02` with D01-final
`52edc411c59def4a91b763007897953d77e2560d` and D03-final
`97419a954cade4b9f8aa5806aba9b61fa43fff51`. Round references below
refer to the draft research matrix. Historical providers were not rerun.

## Smaller equivalent first · Advisory

Keep zero public aggregates, fields and dispatch entries. Retain the five
constants. Merging busy with pending loses the grant decision. Merging
invalid with failed loses the retirement decision. Restrict each phase
to the existing subset and keep infallible gain reads and PCM conversion
free of status processing. No queue wrapper or separate D05 ticket ABI.

Delete independently configured identity components where the binding
already proves them. For the serialized two-cell catalog, bind collection
to the submitting owner and queue. If their lifetime excludes old sessions,
slot plus generation suffices (8 versus 12 example bytes). Retain session
where old replies can cross rebind. A dedicated pinned cell can use its
lifetime. State that the route and catalog examples' identical Ticket
layout does not make their values interchangeable. Check the pairing
offline for fixed paths. This needs no universal provider ID or runtime
lookup.

## P1 · Material · Prove service progress through occupied completions

Amend the header's final admission paragraph and README lookup bound.
Require a bound on steps per accepted operation, work ahead, useful
service gaps, observation per live ticket and any collection that gates
the next service. Reject a strict dependency if these cannot be bounded.
Budget admission delay separately. Keep service and collection charged
to their actual owners, including during drain.

The seven-block claim works if each prepared index lookup completes in
one service and the worker can advance past a finished but uncollected
head. Make both assumptions explicit. Two accepted requests just after
block 0 can finish at 2 and 4 and be observed by 5 and 7. If the first
terminal cell blocks service until collected at 5, the second may finish
at 7 and be observed at 10 under the same two-block service opportunity
and three-block observation limits. R215 in the analysis already warns
about blocked heads. If only one ticket is checked per three blocks,
that is also insufficient to promise a three-block gap for each of two
tickets. Specify the check quota or schedule. No new queue fields or
poll loop are needed. Charge up to two checks per observation round
for the simple seven-block fixture.

## P2 · Material · Resolve absence before committing a Circuit binding

Reconcile README “missing ID completes failed” with “known missing
flipped slot” and the rule that failed exposes no payload. The shown
lookup_collect returns only status and an Asset usable on done. A caller
cannot infer confirmed absence from failed when catalog revision or
service failure is also possible. That distinction changes audible output.

Use the smaller existing option from the research. Establish intentional
empty slots from the prepared source map before submitting any lookup.
Only a validated empty mapping selects the null binding. For a required
ID, busy keeps selection unchanged, pending retains the loan, and failed
leaves preparation uncommitted. If the catalog itself must establish
absence, define it as a valid typed negative on done for the requested
revision. Pick one source of truth in the example. No sixth status,
device branch or extra sample-time test.

For Tracks and Rhythm replay frame 7000 (block 218, offset 24) with a
known empty flip, failed preparation for a required ID, a full queue and
a prepared range arriving late. Only the first deliberately installs
an empty binding. Late service uses the declared miss fallback without
a stale attack. Keep lane B and unrelated Tracks voices intact. This
preserves the R200 fixture and R263 selection boundary. Keep parsing,
seeded selection and restricted export outside PB. Preserve original
bytes and unknown fields and require explicit separate-copy approval
after loss preview.

## P3 · Material · Close coupled deferred admission

Extend “resolve all coupled refusals” to explicitly cover submit and
terminal collection. Both can mutate ownership. For two required sends
sharing one remaining cell, two independent availability checks can
both pass before the first submit consumes it. Cancellation cannot undo
an accepted effect. Likewise collecting the first result before a second
is ready consumes its ticket even though the pair cannot yet publish.

Require the owner to prove aggregate capacity and exclusive admission
through commit, use one provider operation for a genuinely atomic effect
(as in the two-cable revision change), or reject the coupled plan.
If results arrive separately, retain the first copied result or pinned
range privately until the join and budget its lifetime. Never recollect
a consumed ticket or promise atomic external effects from capacity alone.
This applies D03's first-mutation rule and R264 partial-effect evidence
without adding a generic reservation API. Independent calls stay direct.

## Checks and limits

Pinned examples passed host C++17 syntax and assertions with
`-Wall -Wextra -Werror -fsyntax-only`. The timing cases are manual
bounds, not measurements. Replay the above cases plus stale route
revision, cancellation racing success and old completion after reuse
on Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3. Include V08 PC/WASM
Circuit PCM and cut parity. No hardware, linked timing or device fidelity
qualification.
