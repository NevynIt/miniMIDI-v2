# D03 · Independent planner review 2

**Verdict — approve.** No material planner issue remains in D03-refine
`a0183f4760f68c2868654d610ea569b0ec0250c9`. Checked the header,
examples, README and responses. Both pinned first reviews trace to draft
`fa174227ac7da36b70aa5e9357bc30284f1bcea3`. Used its D01 and D02
final pins for the example check.

## Resolution

- **P1 · Action storage.** The producer owns one pool with a total
  bound of 94 transitions for 47 immediate steals. Any slice can use
  the full pool. Explicit jobs pin it through the last reader. Nested
  renders may borrow call scratch. Refreshing empty slices prevents
  replay. The profile refuses before the 256th unmatched attack per key
  and retains stolen FIFO positions. Terminal state determines reuse
  even when an active voice produces silence.
- **P2 · Coupled calls.** The owner preflights the mixed send and tests
  assignment on private state before consumption. Both dispatch forms
  publish at the join. After A advances, unexpected refusal by B faults
  the group without replay. Preserving an earlier mix requires staging
  or proof of safe direct writes. Budget the executed prefix and fallback.
- **P3 · RR readiness.** The meter publishes once on reaching 32 samples.
  Closing at 16 discards the private peak and retires the pin after the
  active call. No future turn is required. Strict deadlines still need
  bounded service gaps.

## Uniformity and evidence

One C function type, one argument, one result word and zero universal
context fields remain. Role determines PB length and D02 determines
MIDI capacity. Mixer, delay, sampler, transformer, clock and mixed jobs
use the same binding checks. Pool partitioning and the terminal step
encoding stay private to the instrument. Neither adds a provider variant.

Pinned examples passed host C++17 syntax and assertions with
`-Wall -Wextra -Werror -fsyntax-only`. Independent arithmetic enumerated
147,440 nonnegative three-slice length combinations totaling at most 94.
All exclusive ends fit the pool and byte cursors. Separately rounding
244, 152, 476 and 376 bytes to D01 units gives 1344 bytes before lanes,
tables, MIDI and stack. This checks example bounds only.

V02 should replay both schedules on Linux/Pi, browser, RP2040 and
RP2350 Arm/Hazard3, including dense steals, late releases, tails,
post-mutation faults and cancelled meter turns. Linked costs, target
fit, PCM equivalence and physical timing remain unqualified.
