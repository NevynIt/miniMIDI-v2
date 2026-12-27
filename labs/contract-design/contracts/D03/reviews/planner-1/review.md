# D03 · Independent planner review 1

**Changes requested.** Reviewed the four v1 documents at D03-draft
`fa174227ac7da36b70aa5e9357bc30284f1bcea3` against its handoff pins
D01-final `52edc411c59def4a91b763007897953d77e2560d` and
D02-final `1a80c02b69613bf41a805a4de5fdd9778e3bf30b`.
Historical observations below come from the draft research matrix.

## Smaller equivalent first · Advisory

Keep one C function type, one argument, one result word and zero universal
context fields. Four prepared roles need no runtime selector. Remove
“frames” as an independent PB configuration choice in “Declare per linked
profile”. Derive 32 from the role and derive D02 capacity from the port
type. Keep proved visits, expansion and RR work bounds distinct. Resolve
target ABI and layout once per compatible symbol, placement and mutable
bindings per instance. Count shared code and tables once per linked copy.
This avoids contradictory settings without any new call work.

Do not turn the example layouts into planner variants. Validate all with
the same typed extent, access, lifetime and workload checks. The mixer
needs no event array, the clock no audio, and the mixed job needs both.
Keep the return word because a full transform and a fatal provider fault
require different recovery. No new dependency or interface is needed.

## P1 · Material · Close the assignment to render dependency

Amend “Instrument owns allocation” and the explicit versus batch example.
Declare the action producer, maximum total and per-slice extent, storage
lifetime and last reader for either dispatch form. An explicit assignment
job must write owned storage pinned through all consuming jobs. Its local
scratch cannot escape on return. A manager can borrow its scratch across
nested renders within the same call. Reject an unbound or undersized
slice and bind an empty slice on the next block without replaying attacks.

The three initial actions are a chord fixture. In the stated note-only
profile, starting with all three slots held, 47 attacks with immediate
steals can require 94 transitions, 376 payload bytes or 384 if reserved
as one D01 allocation. No equal three-way slice bound follows from the
total alone. Show one pooled allocation with bounded partitioning and
charge the partition work, or prove fixed per-slot bounds. Keep this
private to the instrument. The planner needs extents and lifetime only.
R229/R249 support tracking identities separately from active slots.
State the example pending-count limit and refusal before exhaustion
so the 128 counters cannot be mistaken for a bound of 128 attacks.

## P2 · Material · Make refusal compose across coupled calls

Qualify “Return 1” and “Caller publishes complete successful outputs once”
with the transaction owner. Before dependent mutation, guarantee the
remaining coupled calls cannot refuse, or retain private tentative work
through the decision. Reject a strict plan lacking either proof. Once
dependent state advances, a later unexpected failure cannot be reported
as clean refusal of the group. Apply fault isolation, D02 recovery and
a safe publication boundary. Preserve prior content by staging where
required. Do not require rollback copies for proven direct paths.

For example, the allocator consumes a retrigger, A advances phase and
B then refuses. Retrying the input would advance A twice. Discarding
the mix alone cannot restore the assignment map. The same issue arises
whether B is a nested call or the second explicit job. Show the common
cheap case with all lane and action capacities preflighted and renders
guaranteed against ordinary refusal. Charge the checks once and account
for fatal fallback separately. This carries the R225 coupled-output
rule and D02 producer transaction through the R249 rack example.

## P3 · Material · Separate RR step success from result readiness

Narrow the publication sentence to outputs complete and due for that
step. Require a prepared completion condition and a bounded retirement
or cancellation path for work spanning turns. Return zero alone cannot
signal a finished result because it also means idle or progress.

In the R231-style Meter, eight samples per turn leave the peak private
after turns one through three. Use the existing next index reaching 32
to authorize one publication and release the frozen input after its last
read. On closure after turn two, discard the unfinished result and retire
the pin safely or budget remaining service before stop. Four eligible
turns imply no elapsed deadline without a service-gap bound. This uses
existing state, no fourth result code, polling or per-sample guard.
It also avoids retaining storage indefinitely when admission closes.

## Evidence and replay

Host C++17 syntax and static assertions passed with the exact three
pinned headers using `c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only`
on examples.cpp. The cases above are manual admission checks and source
estimates. No provider execution or target timing qualification.

For V02 replay explicit and batched PCM, dense steals, late and repeated
Off, same-frame retrigger and tail completion. Include undersized action
storage, coupled refusal, mixed MIDI overflow before audio writes and
deferred or cancelled meter turns on Linux/Pi, browser, RP2040 and
RP2350 Arm/Hazard3. Expect identical ordered actions or declared failure
without double consumption, stale publication or premature reuse.
