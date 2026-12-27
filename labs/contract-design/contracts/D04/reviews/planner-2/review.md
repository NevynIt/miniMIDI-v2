# D04 · Independent planner review 2

**Verdict — approve.** No material planner issue remains in D04-refine
`79e7eabf818b7355df3e9bf942fde19e356d337c`. Checked the header,
examples, README and responses. Both pinned first reviews trace to draft
`0583fbde3a13b8c92eaf299fa1d6474e680a0f02`. Used its D01 and D03
final pins for the example check.

## Resolution

- **P1 · Service progress.** The lookup fixture specifies one useful
  service per request and up to two checks per observation turn,
  including obsolete tickets. With independent completion cells the
  second request can finish by block 4 and be observed by 7. Waiting
  for collection of the first can extend observation to 10. The planner
  must separately cover admission, media readiness and drain.
- **P2 · Circuit Tracks and Rhythm.** Only the validated source map
  establishes intentional emptiness. Busy leaves selection unchanged,
  failed required lookup rejects preparation and late delivery triggers
  miss recovery. At frame 7000 the cut splits block 218 into 24 old
  frames and eight replacement or silent frames. Both profiles use the
  same binding and D01 retirement rules. Preserve lane B, Tracks chords
  and protection against stale releases.
- **P3 · Coupled work.** Two required sends cannot reserve one remaining
  cell. Exclusive aggregate reservation precedes mutation and required
  grants stay private until final commit. Atomic external effects need
  provider support. A collected result stays private through the join
  without recollection. Partial or uncertain writes report effects before
  reuse, giving the owner information to reconcile failure.

## Uniformity and evidence

Five constants remain, with zero mandatory fields, service entries or
jobs. The distinct ticket examples enforce queue identity locally.
Catalog quiescence permits two eight-byte tickets while route replies
crossing rebind retain session identity. These are typed provider data
with one admission and retirement rule. Direct parameter and fixed PCM
calls still avoid queue machinery.

Pinned examples passed host C++17 syntax and assertions with
`-Wall -Wextra -Werror -fsyntax-only`. Independent arithmetic over 36
combinations of two service gaps of 1–2 blocks and two observation
delays of 1–3 blocks confirmed maxima of 7 and 10 under the stated
assumptions. This checks bounds only.

Replay saturation, stale replies, failure before commit and cancellation
after commit on Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3. V08
should compare PC/WASM cuts and PCM for both Circuit profiles, including
empty, failed and late cases. No provider execution, physical latency or
device equivalence qualification.
