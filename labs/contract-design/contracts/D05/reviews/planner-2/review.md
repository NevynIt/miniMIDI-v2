# D05 · Independent planner review 2

**Verdict — approve.** No material planner issue remains in D05-refine
`9415cceb8a933ab47547b7fe53e781862e72c3ff`. Checked the header,
examples, README and responses. Both pinned first reviews trace to draft
`c99a2367338d7c401af1c5b62eef34b4a1ceac4d`. Used its D01 and D04
pins and the referenced D02 communication header for the example check.

## Resolution

- **P1 · Ordered recovery.** Five ordinary records plus two reserved
  releases under one count take 88 bytes, rounded to 128. Readers admit
  all seven. Held state spans batches. Open-batch loss follows accepted
  ties. Loss at closure uses the next reserved batch at offset zero.
  The old session drains releases before terminal status and rebind.
  Budget overlap when the prior batch remains frozen.
- **P2 · Output idle.** Empty holds the current level. A miss at frame
  32 closes grants independently of input recovery. An irrevocable high
  at 33 must precede final confirmed low at 34 in the example. Reject
  strict use without a proven drain and confirmation bound.
- **P3 · Typed PCM.** The direct page contains 32 live mono lanes.
  Admission checks representation, alignment, visibility and disposable
  ownership. An incompatible binding pays for 2048 staging bytes and
  1024 conversions before demand. Partial failure exposes no samples.

## Uniformity and evidence

Five families retain one new 12-byte record with five fields and zero
mandatory functions. Private read and paint tickets distinguish queues
under D04 without adding a dispatch layer. Overlapping pixel writes
require ordered sink effects. The 3392-byte parent span carries only
256 payload bytes. Audio and D02 communication retain independent cuts.

Pinned examples passed host C++17 syntax and assertions with
`-Wall -Wextra -Werror -fsyntax-only`. Independent signed decoding of
FE FF yielded −2 little-endian and −257 big-endian. At 48 kHz the
39112 µs stress gap requires 59 ready blocks before margins. The single
32-block ready page cannot cover it. This comparison sets no device bound.

Replay control closure, stale edges, direct and staged reads, removal
and partial repaint on Linux/Pi, browser/WASM and applicable RP2040 and
RP2350 Arm/Hazard3 targets. For Circuit Tracks and Rhythm, frame 7000
splits block 218 at offset 24. V08 should compare the final eight samples,
held lane B, stale releases, polyphony and consecutive 31/32 fetches
with decode included. Neither profile needs another HAL variant.
No provider execution, SRAM fit or physical timing qualification.
