# D02 · Independent planner review 2

**Verdict — approve.** No material planner issue remains in D02-refine
`31ab6d399ca225104d53f08119a983a84c0dc913`. Checked the header,
examples, README and responses. Both pinned first reviews trace to draft
`ba611d6f0599183ee632da5f083e55439eab5556`, which pins D01-final
`52edc411c59def4a91b763007897953d77e2560d`.

## Findings resolved

- **P1 · Producer transactions.** With 15 free positions a producer
  retains an intact group of 16. A split with one full branch also
  leaves input consumption and release mapping unchanged. Across a
  published prefix the planner must guarantee service or reserve the
  whole window. No downstream inference or group field is needed.
- **P2 · Ordered deposits.** The writer includes future deposits and
  prepared priority when deciding whether append is legal. A clock at
  31 followed by a note at 5 requires separate retained sources and a
  bounded merge or rejection. Reverse arrival at equal offsets also
  requires priority order. Eight unrestricted timed slots cost 1536
  window bytes plus 384 rounded offset bytes. The timing allocation
  follows the region's proven bound and D01 lifetime.
- **P3 · Bounded progress.** Persistent residual service of 15 fails
  admission for 16 intact. An empty next window works only with adequate
  sink service and deadline. A delayed release at frame 63 can precede
  a retrigger at 64 if the retrigger permits delay. Otherwise reject.
  The rule protects FIFO and musical ordering together.

## Uniformity and costs

Both versions use two aggregates, six fields, one 47-event capacity
and no service entries. Singleton ports and fixed internal lifetimes
resolve offline. No new provider layout or per-event timestamp.
Compatible readers still borrow the same prefix. Charge retained inputs,
merge work and release obligations only where needed. Detach separates
revocable work from granted attacks that must precede cleanup. Scoped
recovery requires preserving owner identity before merge. Independent
byte cursors keep one grant each and stop on a short first span.

## Checks and limits

Pinned examples passed host C++17 syntax and static assertions with
`c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp`.
Independent enumeration of two distinct input priorities and all offset
pairs gave 1024 legal direct appends in 2048 arrival cases, including
32 legal ties. This checks the ordering rule only. The examples describe
expected outcomes without executing a provider.

Replay coupled refusal, reverse ties, delayed retrigger, starvation,
detach with another held C4 and partial byte wrap on Linux/Pi, browser,
RP2040 and RP2350 Arm/Hazard3. SRAM fit, sink service and physical timing
remain unqualified.
