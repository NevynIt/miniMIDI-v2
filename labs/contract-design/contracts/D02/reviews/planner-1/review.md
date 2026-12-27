# D02 · Independent planner review 1

**Changes requested.** Reviewed the four v1 documents at D02-draft
`ba611d6f0599183ee632da5f083e55439eab5556` against its pinned D01-final
`52edc411c59def4a91b763007897953d77e2560d`. Evidence references below
use the draft's research matrix. Historical providers were not rerun.

## Smaller equivalent first

Keep two aggregates, six fields, zero service entries and one 47-event
capacity. Removing port loses interleaved cable identity (R209). Narrowing
count saves no allocation unit. Two units hold only 31 records with count,
short of the proposed 32-event score workload. Retain the distinction
between that workload and the mixed R243 trace. A second sparse layout
would add conversion at fanout. Keep independent byte directions and
partial retirement for CDC. Neither MIDI group framing nor an audio clock
belongs on those byte rings.

**Advisory simplification.** Narrow “one binding per directed stream” to
require attachment generation and a cable map only at replaceable or
multiplexed boundaries respectively. Resolve a fixed internal port to
zero and use D01 binding lifetime internally. Share a physical session
generation across its RX/TX directions when they detach together.
This removes redundant configuration and comparisons on score-to-voice
edges while preserving stale rejection on reconnect. Keep one Event
layout and no new tags, queue API or provider-specific capacity knobs.

## P1 · Material · Define the scope of whole-group refusal

In the header's append and overflow paragraphs, make a group a producer
transaction. Before committing dependent state, reserve all coupled
outputs through the first place that can refuse or retain the group.
After publication only the ordered prefix is visible. A consumer needing
atomicity across that boundary must have guaranteed downstream service
or treat the whole input window as indivisible. Reject plans requiring
reconstruction of arbitrary subgroups. For a transform, state which
input consumption and output changes commit together.

The README's 32-event score leaves 15 places. A second source can publish
the same 16 records as one required group or 16 independent sends.
Neither count nor offsets distinguish these cases. A merger accepting
15 would split the first case. Test that the producer retains all 16
before publishing into the constrained path, or that a whole-window
reservation refuses all 16. Include R225 fanout where one destination
has room and another lacks it. No partial attack or changed release map
on refusal. This puts reservation at the owner that knows the grouping,
avoids a per-record group field and bounds retained storage offline.
A retained 16-record payload alone costs 64 bytes plus any timing and
queue state.

## P2 · Material · Admit ordered writes as well as counts

Amend “Append whole groups” and “Merge by offset” together. Permit direct
append only when the concatenation already meets final order, including
prepared input priority on ties. Otherwise schedule one bounded merge
from separate ordered sources before publication or reject the binding.
Include earlier future deposits in both ordering and available capacity.
Do not require a published prefix to be rewritten under readers.

For P02/P06 and P22 (R242 and R233), deposit a future clock at offset
31, then supply a note at 5 for that same interval. Both fit. Appending
produces [31,5], violating the offset rule. Equal offsets also fail if
the later writer has earlier input priority. The README's A/B merge
works because it still has both sources. Verify [5,31] and reverse
arrival on a tie. Charge the extra source lifetime and merge visits only
where necessary. The ordered case remains direct.

**Related admission edit.** Bind offset presence once per region. Require
a proven maximum live prefix worth of offset bytes per slot, default 47
when unrestricted, under the same D01 geometry and retirement. Absent
inputs contribute zero offsets. Reject a timed path that drops required
offsets. For eight unrestricted slots a contiguous side array needs
376 bytes rounded to 384, giving 1920 bytes with the windows. This
avoids a variable allocation per count and a second format negotiation.

## P3 · Material · Prove bounded progress for intact sends

Move the research note's backlog, service gap and delay requirements
into the header's FIFO rule. Check that the oldest indivisible group
can actually fit in residual service before its deadline, after existing
reservations and sink limits. Include the delay of releases behind it.
Reject if no bound exists. Preserve order without polling or bypass.

With 32 places reserved every interval, an occasional 16-event group
can wait forever despite 15 spare places per interval and low average
traffic. The README's guaranteed empty next interval passes for a
47-capable sink. Its 129-message detach drain takes three services only
if each can carry the stated prefix. At four messages per service
(R237 fixture only), it needs at least 33 services if divisible into
individual sends. Budget this at the boundary without shrinking Window.
These are offline checks with no additional runtime fields.

## Evidence and replay

Pinned examples passed host C++17 syntax and static assertions with
`c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp`.
The admission cases above are manual counterexamples and size estimates.
For V03 replay them alongside velocity-zero retrigger, two-source detach
with a surviving held key, stale generation and partial byte replies on
Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3. No hardware, transport
throughput or target timing qualification.
