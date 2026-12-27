# D08 · Approved interaction and shared state contract

The header and acceptance answers match revision `2cbc01a0872cbb756144ddc8b7665a0d90189513`. The Consumer Engineer supplied the examples, library, renderer, player and verifier.

| Approval | Git revision |
|---|---|
| Planner | 3ccb9a68a85f2af056f140973e319b728744493a |
| Runtime | d29dc77e2fea7814735e2a59befe358e73361bdc |
| Consumer | c439bd2dce9858e3eb1a3f06e7fce3bac9247f57 |

## Five tests

1. **Independent extension.** A headless pedal recalls a pair of loop limits. A reversed range tentatively changes a private copy and fails validation. Both original limits survive. A busy request succeeds on retry. Duplicate toggle suppression prevents undoing a valid change.
2. **Isolation.** D02 and D01 suffice for the header. One owner chooses one reducer per domain. Compile-time type comparison rejects a null reducer even with GCC 12 undefined-behavior instrumentation. Mapping, score navigation and painting stay in consumer code.
3. **Coverage.** The consumer applied a knob then automation at frame 8, changed a route at a boundary, retried a held release through current wiring and kept Panic available with a full queue. The startup guard returned scratch storage once. Physical cleanup remains an adapter obligation.
4. **Uniform preparation.** Reserve queue slots, steps and replies for outstanding plus new work. Even a disconnected writer costs one retirement. In the example two route edits at 300 modeled cycles each need 600 cycles and two replies. A 450-cycle range edit fails admission at 449. These are arithmetic checks.
5. **Unused cost.** The direct level and held key each use two bytes. On x86-64 the example route domain uses 80 bytes, the editor 48 and each peer 24. Headless operation omits the six-byte lamp array. Charge endpoint checks, candidate copies, receipt clearing and synchronized handoffs separately.

## Ownership and coverage

The full 57-unit and 90-capability matrix is in D08/v1/analysis.md at 9037ead3e9da99be6885be241258c52532b407ff. The following responsibilities include design inspection beyond executed fixtures.

| Area | Responsibility |
|---|---|
| I01–03, I05, I07, I09 | Normalize input, bind units, capture original gestures and reserve release capacity |
| I04, I06, I08, I10–11 | Project applied snapshots, keep navigation private and submit requests outside critical deadlines |
| L01–04, P01–07 | Apply whole bindings and due writes in order. Preserve literal cable edits, jumps and committed releases |
| L05–08, P08–24 | Pin prepared generations, reconcile voice ownership, expose readiness and validate remote messages |
| Engine and tools | Retire startup resources, reserve independent Panic service, bind schemas and replay controller races |

Tracks and Rhythm keep held edits tied to the original part, pattern, step and parameter. Preserve ordered automation across frame 31 and the next frame 0, independent sustained Tracks chords, choke and stale releases. Missing replacements require explicit fallback. Full scene, timing and remote compensation checks remain V08 work.
