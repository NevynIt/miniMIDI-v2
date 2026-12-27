# D06 · Approved cooperative scheduling contract

All three reviewers approved revision `9d1424a4071ea240fcac1e7ade44c87169586e81`. The header and acceptance answers are unchanged. The Consumer Engineer supplied the examples, library, renderer, player and verifier.

| Review | Approved input |
|---|---|
| Planner | 6a3d6237585eb7da72d74d6b0336aef6988a7644 |
| Runtime | e2af30222a067fcff9dab0e0217af97b47ae84e5 |
| Consumer | 28ba3547f74fd9bc470567097baec5937feda5ec |

## Five tests

1. **Extension.** The recorder scans a borrowed block for rail samples and publishes a count on a separate turn. After a slow scan the retained count reaches two. The storage consumer separately collects a 2048-byte range. Both use the same scheduler. Keep metering, synthesis and transfer policy in consumers.
2. **Isolation.** D03R and its D02 and D01 dependencies suffice. Checking exact signatures before type erasure prevents lost owner updates and truncated time. Independent observers preserved absolute positions above 2³³ and 2⁴⁰. The five invalid signatures fail at compile time.
3. **Coverage.** The table below summarizes the 57-unit, 90-capability matrix in D06/v1/analysis.md at b574371077555f1b0df48c25df9560177d002b39. Most mappings are design inspection. Execution covers the clients, timing and bank traces and musical loop.
4. **Uniform preparation.** Reserve the sum of block bounds, the largest single turn, mandatory service and margin. Reject cross-core owner sharing and insufficient budgets before replacing a plan. At 150 MHz and 48 kHz the recorder core reserves 1000 + 2000 + 14000 + 6000 of 100000 cycles. Its 77000 spare cycles authorize no second turn. A pending transfer may overlap a scan on separate planned banks. Physical overlap remains unverified.
5. **Unused cost.** On x86-64 Core occupies 32 bytes, Entry 24 and optional Cadence 16. An empty tick reads the clock once. One block job with a deferred or granted turn reads it four or five times. Each selected entry adds one indirect call. Keeping the cursor avoids a second driver. Include report clearing and linked helpers in SRAM costs.

| Work | Responsibility and limit |
|---|---|
| E/T execution and time | Plan before activation, supply release-relative clocks, check external tails and supervise stalls independently |
| P01–07 routing, sequencing and mixing | Order block jobs and budget simultaneous expansions and releases |
| P08–16 instruments and effects | Include polyphony, stealing, operator, history and tail bounds |
| P17–22 conversion, analysis, VM and capture | Charge calls to owners, snapshot delayed input and reject unbounded paths. D09 owns Lua slicing |
| P23–24 and interfaces | Prove rotation lead including deferrals and completion. One turn, one deferral, one completion block and 64 extra frames need 160 frames |
| Libraries and HAL | D04R accounts for calls. D05 owns retirement. Reserve IRQ, bus and bank interference independently of optional turns |

Tracks and Rhythm share the schedule. Budget scene bursts, frame 31/32 ordering, automation, choke and stale releases. Pin generations through the last reader. Keep an admitted fallback for missing flips and preserve independent sustained Tracks chords. Repeated flips, remote lead compensation and full profile comparison remain V08 checks. No format switch belongs in the scheduler.

A returning overrun can defer a turn without missing the block. A late completion faults independently. A stuck operation cannot return a report. A separate supervisor must enforce recovery. Hardware deadlines, worst-case execution time and physical concurrency remain unqualified.
