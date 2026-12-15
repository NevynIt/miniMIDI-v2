# Starter / copied-lab guidance

Read the parent `labs/AGENTS.md` when working in the repository, then this directory's `BRIEF.md`. This file adds no permission to edit sibling labs or firmware. The first synth agent's narrowly expanded scaffolding scope is specified in `labs/synth-engine/START_HERE.md`.

The starter implements only an integer-gain example. Do not describe it as a synthesizer, a completed fixed-point library, or proof of Pico readiness. Keep the standard commands/layout, but replace `lab_core`, `lab` and the gain example with names and APIs appropriate to the experiment. No algorithm, numeric representation or UI framework is mandated by this template.

Validate the actual native, WASM and browser paths before expanding functionality. Update `docs/verification.md` with commands and results, including failures and blocked checks. A copied template has no inherited verification status. Keep `README.md` consistent with that record.

Maintain one portable implementation, caller-owned bounded core buffers, explicit errors, deterministic fixtures and a thin browser bridge. The sample JS allocates temporary WASM buffers for offline inspection, not a real-time audio loop; reuse preallocated buffers in any future live audio adapter. Retain a headless test path independent of the UI.

Do not install dependencies implicitly during configuration, commit generated build output, or add a shared runtime. Keep reusable scaffold fixes separate from experiment-specific development. Follow all shared acceptance and documentation requirements; this starter's smoke tests are only a beginning.
