# C++ contracts a musician's developer can use

Start from an empty client. A developer reading the header must be able to identify the objects, instantiate them, connect them, discover legal operations and tell what is prepared offline, what runs per block and what the type system guarantees. Optimize for ease of correct use, planner uniformity and measured or explicitly estimated runtime cost. Never score a design by how few declarations it contains.

## Architect

1. Research real musical workloads, prior experiments, architecture and primary external sources as specified in the workflow. Start fresh from requirements. The retired CD campaign is excluded as design input.
2. Sketch the client first. Put reusable types, views, bindings, operations, results and invariants in contract.hpp. Implement enough real portable C++17 behavior to use the API. Prefer simple values, named units, const views and setup-time validation where they prevent mistakes. Distinguish compile-time rejection, preparation errors and runtime faults. Explain only the invariants that signatures cannot express. Keep long rationale and research in Markdown.
3. Show how a prepared connection becomes a bounded runtime operation. Separate a typed C++ facade from a thin platform ABI where needed. A bare function pointer, status list or offset helper alone cannot satisfy this brief. Do not invent a framework, mandatory allocation or a per-sample check to make the API look substantial.
4. Write examples.cpp as an independent executable client with main. Include real header calls, musical input, expected and actual output, and a checked boundary or failure. Return nonzero on mismatch. Client code may supply storage, notes, assertions and transparent mock device edges. It must not define missing shared types, implement contract algorithms, duplicate scheduling rules or hardcode the result. If deleting the header leaves the demonstration essentially intact, revise the design.
5. For each revision document build and run commands and observed output. Use c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo followed by ./demo. List pinned dependencies and exact include paths. Check target portability separately. Offline fake transport cannot qualify physical timing.

## Independent reviewers and coordinator

Each reviewer first uses only the pinned header, its declared dependencies and the use case to write a small independent client.cpp in their own review folder. Then inspect the examples and research. Compile, link and execute the client and the Architect's example. Record commands, observed values and failure behavior in review.md. If a necessary operation is missing, submit the attempted client, diagnostic and a change request instead of filling the gap locally. Repeat against v2. Never share probes during the same pass.

- Planner reviewer prepares and connects real objects and attempts one invalid configuration. Identify which error the compiler or planner catches and any conventions the caller must guess.
- Runtime reviewer exercises a meaningful musical change and a boundary or fault. Trace output and lifetime through actual calls. Account for work and storage, distinguishing direct access from synchronization and setup from hot-path costs.
- Both must reject missing public behavior, examples that implement the architecture or materially ambiguous use. Propose a simpler alternative only if it preserves usability. Existing two-pass stop rules apply.
- Coordinator inspects the code, reproduces executable checks from exact pins and records outcomes before acceptance. A first-pass report exposing a failure can advance to refinement. Both second-pass clients must succeed. Verify final header and example match v2 and rerun them before publication acceptance. No syntax-only approvals.

## D01 first test

Prepare one eight-slot, 32-frame audio track with two readers. Schedule a future click, advance to hear it, edit history and verify both readers see the intended samples. Exercise wrap, out-of-range rejection before masking, an in-flight simulated DMA borrow, and stale completion after reuse. Make the ordinary local path direct. Show which boundary enforces safe reuse without imposing a lease on every sample. Reusable track geometry, access and transition logic belong in the header. Simulate only the external device. Print a short trace of actual sample values and rejection outcomes.

## Publication

Lead with the musical task, a compact wiring diagram, a runnable client excerpt and its observed output. Provide the exact header and example as readable source and relative downloads, build instructions and dependency links. State the cost, unsupported cases and evidence limits. Keep the approved Labs return link and mobile checks.

For musical examples, visitors must be able to hear the result directly on the page. Provide user-initiated Play, Stop and Mute, a meaningful control and synchronized feedback. Use the actual C++ contract via WASM, explain the audio path and verify nonzero audio, mute and stop. Embed assets for offline use. A numerical trace alone is insufficient. Where sound has no useful role, demonstrate the behavior interactively and explain why.
