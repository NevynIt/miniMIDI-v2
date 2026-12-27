# Consumer pass two · approve

## 1. Independent extension

I chose a stereo wiring check. A reversed lead can cancel the signal during mono fold-down. Polarity consumes two borrowed PCM windows, computes 32 signed products with a 64-bit accumulator and publishes the latest sum to a pinned cell on a serialized service turn. No audio destination or event stream is required. A negative reading indicates opposition in these controlled fixtures. Silence and unrelated stereo material need separate interpretation.

In examples.cpp null setup fails, idle precedes input, opposite signals give −516128, service after stop fails and fresh preparation with matching signals gives +516128. Separately the stopped solo destination containing 999 is cleared before reuse and a fresh empty block stays silent. The probes exercise owner recovery without inducing a partial DSP fault. No shared addition requested.

## 2. Remove the examples

CHECKS.md compiles the header alone with the pinned D02 and D01 headers. Work, Setup, Ports and the serialized entry rules suffice. The host owns block order, preflight and output disposal. All note, gain, history and reporting policies live in support.hpp.

## 3. Coverage

Using the D03 audit unit numbering at 358866cc21ad0c46d3907133539fc1e47bf44939, these are shape checks, not full implementations of each capability.

| Units | Evidence and scope |
|---|---|
| P01, P03 | Soften caps velocity while retaining release and offset. Blend averages two windows. Both run directly. |
| P08, P13, P20 | Player combines D02 input with PCM output. One and three lanes share a table. Fourth attack steals oldest, stale release leaves 381, live release gives 254. Native solo call executes. |
| P11, P12 | Tracks drums and Rhythm share the tested single choke group. Retrigger resets the transient at frame 2. Flip at 7 cuts even on missing asset, old key release at 8 spares replacement and CC gain at 10 gives −32 or silence. Tracks synth chord uses separate slots. |
| P14, P18 | Echo returns half amplitude exactly 1500 blocks later. Polarity exercises sink and service. |
| P02, P04–07, P22 | By inspection compose timed events, control snapshots and retained counters. Scheduling and physical CV belong to D06 and D05. |
| P09–10, P15–17 | By inspection substitute kernels or external arenas. No proof of computational fit or conversion quality. |
| P19, P21, P23–24 | By inspection bounded steps can service prepared state. VM execution, storage, transport and suspension remain separate integration work. |

Fixtures assume channel one and distinct keys for overlapping release obligations. Same-key ambiguous releases require upstream identity policy. These synthetic tests omit file conversion, simultaneous full arrangements and V08 long replay.

## 4. Planner uniformity

admit compares each job with a remaining budget for ports, voices, rate and entry availability before prepare. Trio fails the solo limit. The same wider budget accepts Trio and Polarity independently. Echo rejects 1501 blocks. The owner pins an exclusive zeroed 96000-byte arena through stop, separate from borrowed ports. The supplied extent must be truthful. A full planner still reserves aggregate memory, deadlines and event room. One input permits 51 events, Soften emits at most one per event. Player scans at most N slots per release and performs bounded linear selection and ranking per attack, plus 32N slot checks. No planner branch depends on processor identity.

## 5. Unused cost

Host Job sizes in bytes were 3 for Blend (empty setup and processor plus active flag), 24 for Echo, 32 for Polarity and 56/88 for solo/trio including 4/8 bytes of slot index. Blend has no voice state, history, event traversal or service export. Setup copies occur on preparation and clearing at stop. PB takes references with active and block checks. One trio call traverses the input once with up to 96 lane ticks versus three solo entries with the same tick ceiling, three sets of entry checks and 168 bytes plus external routing and mixing for equivalent assignment. Native wrapper sizes exclude kernel bodies. Template specialization can duplicate code across dimensions. These are host observations and operation bounds only. Remeasure SRAM and deadlines on each physical target before deployment.

## Playback evidence

The refined header clarified native entry selection. The unchanged first-pass clients passed again against v2. The new listen.cpp also runs Player through WASM. The same three ordered attacks per pulse produce different PCM for one and three slots. At 320 CSS pixels the offline player passed signal, mute, resume and stop checks. The browser owns one 96000-float preview array in WASM plus a Web Audio copy. Neither belongs in a firmware job. These checks cover synthesized preview audio and leave acoustic quality, hardware timing and full cross-profile replay unqualified.
