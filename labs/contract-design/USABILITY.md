# Five acceptance tests

A contract is the smallest reusable interface plus executable behavior that makes its rules reliable. Use typed classes, inline operations and constexpr checks when they simplify correct use. Measure generated costs. A direct function with a build-time convention can be sufficient.

Record an answer, evidence and limits for each heading in acceptance.md. Each reviewer and the Consumer Engineer independently address the same five questions in review.md. A claim without evidence stays open.

## 1. Independent extension
Can a developer implement something new without editing the contract? Compile and run a previously unprompted use and a failure case using only public interfaces. Show declaration, wiring, preparation, execution and recovery. No substitute scheduler or reimplementation of missing behavior.

## 2. Remove the examples
Can a developer understand and use the header with every demonstration removed? Compile an isolated translation unit against declared contract dependencies alone. Keep policy, presets, DSP algorithms, adapters and demos in separate consumer files unless evidence shows a shared invariant belongs in the contract. No imports from examples into the contract.

## 3. Coverage
Map relevant units and capabilities to direct support, composition, another owner or a concrete gap. Cite code or test results, distinguishing inspection from execution. Cover distinct processing shapes, resource limits and Circuit profiles. Do not equate one example with generality.

## 4. Planner uniformity
Can one preparation rule handle unrelated implementations? Show a pair with different dimensions or bindings, including unsupported admission. Expose bounds, lifetimes, ownership and costs without module-specific planner switches.

## 5. Unused cost
Does an unused feature impose storage, branches, dispatch, copies or work? Compare minimal and enabled configurations using sizes, generated objects, operation counts or explicit bounds. Explain unavoidable costs and challenge unnecessary ones. Host measurements are not hardware timing.

## Independent consumer rule
The Consumer Engineer authors examples, reusable support libraries and demo sources in consumers/1 and consumers/2. Keep the header read-only. Choose an additional real workload independently before reading previous demos. For each requested change provide a failing probe, the general invariant, at least two distinct beneficiaries, why composition fails, the smallest shared operation needed and likely planner/runtime costs. A single workload belongs in consumer support. No requests for preset-specific fields, callbacks or branches. The Architect chooses the solution and may reject additions. Never weaken a test to hide a gap.

Planner and Runtime reviewers write only small independent conformance probes, never the product examples. No same-pass sharing. All roles compile and execute their own applicable code using C++17 with -Wall -Wextra -Werror. Include commands, expected and actual output and dependency revisions. Failed probes may request changes in pass one or block in pass two with diagnostics. The coordinator independently repeats consumer and reviewer runs against exact pins.

For musical examples, visitors must be able to hear the result directly on the page. Provide user-initiated Play, Stop and Mute, a meaningful control and synchronized feedback. Use the actual C++ contract via WASM, explain the audio path and verify nonzero audio, mute and stop. Embed assets for offline use. Where sound has no useful role, demonstrate the behavior interactively and explain why.
