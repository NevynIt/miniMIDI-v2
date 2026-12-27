# Distributed consumer review · pass two

**Approve.** No missing common operation surfaced.

## 1. Independent extension

A remote recording engineer can locate clipping without receiving another PCM channel. rails encodes one bit per signed rail sample. In monitor the next packet arrives first. A duplicate cannot replace it. The missing earlier interval closes as a gap and its delayed packet is late. The next interval reports frames 0 and 31. After replacement an all-zero bitmap with ok denotes a valid quiet block. A gap with the same bytes means unknown. This distinction keeps dropout out of the clean-recording count.

The monitor uses its own grant and three-block lead. Replacing a live selection fails. After withdrawal and modeled retirement the owner selects plan 99, obtains a new generation and creates fresh endpoints. The original packet, a current packet with only the generation changed and a packet four positions ahead are refused. The valid packet still succeeds.

## 2. Remove the examples

CHECKS.md compiles the header alone with the pinned D01 dependency. No transport driver or example import is needed. The consumer defines signed little-endian PCM conversion, diagnostic bit order and capacity policy. Packet is an in-process fixture. A real adapter verifies provenance, integrity, exact length and fields before accepting a decoded value. No pointers or struct padding are sent.

## 3. Coverage

| Shape | Evidence |
|---|---|
| P03 audio routing, H13–20 | history models a two-node route from worker 1 to a local subscriber. Two priming gaps advance D01 history. A listener joins at the sixth cut and reads −103 now and −101 two blocks earlier. No receiver reset or relink. |
| P18 analysis | Four-byte monitor in the same API with independent sender and receiver clocks indexed by a shared epoch. |
| Controller and three workers | Controller-local records for nodes 1–3. Starts above block 2^32 reject unaligned frames. Out-of-order writes and premature readiness fail. Missing node 3 is isolated, its delayed write refused and its retry starts in generation two. Worker 1 stays authorized through worker 2 replacement. |
| P06 transport, P11–12 sample instruments | By inspection both Tracks and Rhythm require the same absolute frame basis, committed releases and cue lead. Preserve ordered offsets across 31→0, pin sample generations through old readers and keep independent synth voices separate from choke groups. Never replay a missed attack. |

The initial local epoch, verified content, synchronized writes, quiescence and future start approvals are inputs to this simulation. Cold boot assumes a flash controller with approved sequential SWD bootstrap for passive flashless workers. The draft's Compute map shares GP16 clock with separate GP17–19 data and GP20–22 reset controls. No extra wiring is assumed. The test models a stopped plan replacement through ordered 2048 and 1024 byte acknowledgements. Actual D10 load, verification, reverse teardown and activation remain external. A resident TDM receiver needs its own protected resources and disjoint staging. R280's probe-assisted experiment cannot establish autonomous boot or full-width service. No live overwrites, board transfers or V08 replay were attempted.

## 4. Planner uniformity

admit checks one physical lane at a time with the same writer, resource mask, framing, lead, power-of-two receiver and RAM rules. The two example writers need separate lanes. Collision fails. At 48 kHz one 16-bit position carries 64 bytes per block. With 36 diagnostic bytes and eight assumed framing bytes, PCM needs 108 of 128 bytes and the bitmap 48 of 64. At 1500 blocks/s these are 162000 and 72000 bytes/s. The bitmap lane reserves another position for a separate channel. PCM cannot fit its one-position assignment.

Two-block PCM lead accepts a modeled 63-frame bound and rejects 65. Three-block telemetry accepts 80. Early arrivals before the source cut require more slots than lead. Four work for both, two fail for PCM. D11 must independently qualify simultaneous lanes, hardware mapping, frame sync and D06 worst-case service including skew and guard. Deployment uses a separate stopped budget. At one payload byte per frame a 3072-byte replacement alone would take 64 ms, excluding setup and verification.

## 5. Unused cost

The host sender occupies 48 bytes, each controller worker record 40, the four-slot PCM receiver 312 and the bitmap receiver 72. The optional D01 history adds 256 payload bytes plus its track. Omitting monitoring eliminates its 32 comparisons per block, sender, packets, receiver and lane allocation. Each successful send, receive and take copies one fixed payload. No per-sample network lookup or runtime barrier is needed. These are host observations. Qualify actual target costs separately.

## Revised decoder rule and playback

The v2 header matches the draft byte for byte. The original host probes passed again. The added distinct check examines one row per independent producer at a common decoder. Two lanes pass fits separately but collide on ticket and channel despite different leads. Changing the second channel from 10 to 11 passes. Run this check after grouping identical fan-out and before enabling ingress. This costs a pairwise scan offline and adds no packet fields. Physical lane provenance still needs adapter validation.

The preview uses a prepared two-block lead and four receiver slots. It runs the public sender and receiver once per interval with a simulated cut order. During beat three, one mode presents packets after take and checks late. Another substitutes the previous generation before receive and checks stale. Both yield 750 gaps and zero remote samples for that beat. The local bass keeps playing. Beat four matches the uninterrupted reference exactly. These are replayed delivery faults, without a hardware lease change or physical wire.

The player stores 96000 floats and four beat counts plus a Web Audio copy outside the contract. The native and browser renders matched byte for byte for each mode. Real transport latency, cold bootstrap, speaker output and full V08 remain unqualified.
