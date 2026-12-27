# D01 · Independent planner review 2

**Verdict — approve.** No material planner issue remains in D01-refine
`e28a92f0565c6e8da0e147ee8da7e889154853a6`. Checked the header,
examples, README and responses against the first reviews pinned by its
handoff. Both trace to root draft `9668f6966bf89be7f8bc916d41e0e541aa1c6490`.

## Resolution

- **P1 — retention.** One region has one N and F. The planner derives
  H and mask after bounding all users' spans and moving taps. At F=3,
  −129 samples requires five history blocks. Eight blocks fail even
  though the address aliases the future click. Sixteen fit at 1024 mono
  bytes. Intentional aliases still participate in conflict checks.
- **P2 — ownership.** Timed delivery distinguishes blocks 9 and 17
  despite identical slots. An untimed display can pin one request through
  cancellation and retirement without an audio timestamp. Both apply
  the same binding and lifetime proof. Publication freezes even pending
  TX grants. The edit at t=10 needs retirement before recycle at t=14.
  Failed direct RX requires disposable storage and recovery after retirement
  before history access. Preserving an existing edit justifies staging.
  These choices follow from the access schedule and data lifetime.
- **P3 — clock bounds.** Empty startup padding avoids fictitious deliveries.
  At F=3 the last legal t is 2⁵⁹−4, with the final sample exactly at
  UINT64_MAX. The owner checks once per window.

## Uniformity and cost

Both versions expose zero public types or fields and one unchanged
three-argument constexpr expression. No new provider variants or
dependencies. Static tables and scratch retain bounded pointers. PCM
and counted events share addressing and require compatible layout,
bounds and empty semantics. Event encoding stays outside D01. Local
ordered reads and edits need no lease, copy or per-sample test. Budget
one 64-byte mono clear per normal advance and include recovery and
completion work where applicable. These are source costs only.

## Independent checks

Pinned examples passed `c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only`
with the pinned header. Host arithmetic checked 87,360 offsets across
N=1,2,4,8,16,32 and every F. For −32N ≤ x < 32N, floor(x/32) in
[−H,F] agreed with 0 ≤ x+32H < 32N. The last legal window ended at
UINT64_MAX for each geometry. These checks cover arithmetic and examples.
Replay ordered edits, alias rejection, wrap, busy TX, failed RX and late
cancellation on Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3 before
release. DMA coherence and timing remain unqualified.
