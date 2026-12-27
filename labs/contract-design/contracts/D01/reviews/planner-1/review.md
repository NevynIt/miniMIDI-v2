# D01 · Independent planner review 1

**Changes requested.** Reviewed the four v1 files at D01-draft
`9668f6966bf89be7f8bc916d41e0e541aa1c6490`. The root handoff has no inputs.
Evidence below refers to that draft's analysis matrix. Prior experiments
were not rerun.

## Smaller equivalent first

Keep zero public types, zero fields, one three-argument expression
(`slot`), one typed storage model and one optional track calculation.
No additional dependency beyond `<cstdint>`. Removing the expression
would distribute signed wrap arithmetic across providers. Removing F
would lose the recycle boundary even with identical capacity. Retain the
power-of-two rule and charge actual rounded storage. A seven-block
minimum needs eight mono blocks (512 bytes versus 448).

Delete independent endpoint choices for track geometry from the planning
interpretation of “Owner prepares F” and “Bind mask”. Specify one N and F
per shared region, with N also its typed block count. Derive H and mask
once. Readers supply access needs and share the resolved geometry.
Keep placement, typed extent, access order and lifetime in the prepared
plan. Neither a per-reader clock nor a format switch belongs in D01.
These edits preserve the estimated pointer plus optional mask and one
ordinary mono reset per advance. No extra local calls, copies or fences.

## P1 · Material · Prove retention before reducing offsets

Amend the header's “For intentional circular access only” paragraph.
For every access requiring specific frames, bound the earliest and latest
touched blocks relative to the job snapshot, including interpolation,
span endpoints and independent head movement. Round negative sample
positions toward minus infinity. Across users of a region require
`H >= required past` and `F >= required future`. Reject an unprovable
strict access or replan. Apply modulo only for addressing or a deliberately
circular tap. Include physical aliases in the conflict schedule either way.

The README click at t=6 occupies block 9. A P14 delay requiring block 1
at −5 would read that click from slot 1 with N=8 and F=3. This is correct
for the illustrated intentional alias and wrong for a five-block delay.
Keeping both needs at least 5+1+3=9 blocks, hence N=16 and 1024 mono
bytes. Reject on a 512-byte budget. Even a −4 block tap reaching one
sample earlier needs that fifth history block. This follows directly
from the R207 edit example and the P14 moving-tap use case. It needs
one offline extent check shared by PCM and scheduled event windows,
with no runtime mode flag. D02 still defines event capacity and empty
state. Equal allocated bytes alone cannot establish compatible typed
layout, count bounds and reset semantics.

## P2 · Material · Scope asynchronous identity to the binding

Replace the unconditional “check live epoch, binding, range/channel,
full absolute interval and phase/deadline” with a common rule. Prove the
operation still owns this live binding and range for its scheduled use.
Discharge fixed facts at preparation. Check remaining dynamic facts
before granting access or accepting a result. For timed deliveries include
epoch, exact absolute interval, applicable channel and deadline. For
untimed transfers a unique outstanding request with pinned storage until
confirmed retirement can establish identity. Never reuse that identity
while an old completion can still arrive.

The I07 display and P24 prefetch rows (R211 and R215/R269 groups)
need retirement even without an audio interval. Requiring a synthetic
frame clock or channel creates a dependency for each such HAL. Conversely
E06 cannot accept block 9 for 17 even on the same live binding. Keep
the README staging rule when RX identity is unknown before writing.
One lifetime proof covers all providers. Preserve publication and reverse
completion for every conflicting user, including cache-line overlap.
This removes unnecessary comparisons for fixed facts without weakening
the DMA exclusion or adding a request structure.

## P3 · Clarification · Startup and exhaustion

In “Reject rewind or unrepresentable frame ranges” distinguish empty
pre-start padding from actual deliveries. At t=0 with H=4, initialize
four padding slots without subtracting four from unsigned zero or
accepting wrapped delivery labels. Check the last real frame through
the future edge before opening a window. With F=3, t=2^59−3 already
requires block 2^59, outside the uint64 frame domain (R206 matrix).
One owner check suffices, with no sample-path work.

## Checks and replay

Pinned examples passed `c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp`
alongside the pinned header. The arithmetic cases above are manual
admission checks. Costs are estimates. Replay the click, edit, wrap,
full-turn reset, retained-delay rejection, stale delivery and busy-range
quarantine on Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3 adapters.
Include untimed completion after cancellation. No target execution,
physical qualification or architecture change claimed.
