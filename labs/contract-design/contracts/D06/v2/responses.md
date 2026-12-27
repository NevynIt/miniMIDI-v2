# D06 · First review decisions

All three [inputs](handoff.json) reviewed draft b574371077555f1b0df48c25df9560177d002b39. The only behavior change is compile-time admission of operations. See [reproduction and five tests](acceptance.md) and the [inventory](../v1/analysis.md).

## Planner · changes accepted

1. A capture cursor lost updates through a copied owner. A delayed reader lost the high bits of absolute time. Both conversions were legal under invocability checks. Entry now compares the declared pointer type before erasure. Free operations take T& and Block. Members of T take Block or no argument, allowing const and lvalue qualification. Both require exact Result and noexcept. This deliberately excludes implicit base conversions. Pass the declaring base reference consistently for that owner and check hidden aliases offline. The binding cannot detect truncation inside an operation.
2. Isolated inclusion still needs only the D03R chain and standard headers. An adapter per provider would leave direct callers exposed.
3. The wide stamp now survives intact. Both invalid free operations and three invalid members fail compilation. No new epoch conversion or clock policy. Keep D01 lifetime, D02 ordered expansion, D03R failure disposal and D04R inclusive work in the scheduled closure.
4. The same prepare preserves the prior plan after rejecting 499 cycles for a 500-cycle job. At 31501 the turn waits and at 31500 it runs. The 100/101-frame lead boundary still holds. Check rates, aliases, interference and provider eligibility outside that arithmetic.
5. The checks cost template instantiation only. The table still holds an owner, thunk and bound. Keep one preparation path and the optional external progress monitor. A separate PB-only driver would duplicate admission for a cursor and list tests.

## Runtime · approval retained as first-pass evidence

1. Replayed exact cutoff, returning overrun, empty late core, idle service and missed progress. A late success reports the miss before rearming.
2. Keep stable borrowed tables. Continue later PB entries after failure. The failing operation must dispose of unsafe outputs before returning.
3. Service lead includes the entire rotation, deferrals, completion and external delay. A stalled callback requires an independent supervisor. The timeout probe exercises external termination only. Lua suspension remains D09 work.
4. Reject shared owner addresses across cores. Protect mandatory service and margin through the final external observation. Account for bus priority, IRQs, DMA, publication and SRAM closure even with autonomous transfers.
5. Include the review's M0+ memset helper in linked SRAM and budget checks. No custom clear justified by one object. Empty, deferred and granted paths retain their timer reads. The controlled Arm objects in acceptance.md match draft sizes. They use a different clock fixture from the reviewer.

## Consumer · approval retained as first-pass evidence

1. Replayed the recorder and pending page consumer unchanged. A 1001-cycle scan against 1000 retained the report until the next turn. The snapshot reached two. The missed publication and later progress remained visible.
2. Keep extrema counting, publication, storage polling and the synthetic clock in consumer support. None defines a common scheduling invariant. No specialized additions requested.
3. Tracks and Rhythm both require bounded scene bursts, generation pins through the last reader, ordered events across frames 31/32 and safe missing-page handling. Preserve independent Tracks chords, sample flips, choke and stale release handling in providers. Keep remote lead compensation and repeated flips in V08. The recorder and page probe establish scheduling behavior only.
4. A 150 MHz, 48 kHz pair gets 100000 cycles per core. The 159/160-frame rejection boundary assumes one deferral and 64 external frames. Spare cycles grant no extra turn. D05 retains transfer retirement.
5. One indirect call per invoked operation and no scheduler work per sample. Host Entry remains 24 bytes. Recheck PC/WASM consumer behavior in pass two and Pi, mobile and both Pico families before qualification. No physical timing or concurrent bank validation here.
