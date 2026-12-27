# Contract deliverable template

[Workflow](WORKFLOW.md) · [Plan](PLAN.md)

The Architect owns one self-contained final directory per D01–D12. This template is guidance, **not an approved C++ ABI or a new firmware module**. The design agent chooses the actual names/layout after research and reviews. Keep examples small; no production implementation.

```text
labs/contract-design/contracts/Dxx/
  v1/contract.hpp, README.md, analysis.md, examples.cpp, handoff.json
  reviews/planner-1/review.md, handoff.json
  reviews/runtime-1/review.md, handoff.json
  v2/contract.hpp, README.md, responses.md, examples.cpp, handoff.json
  reviews/planner-2/review.md, handoff.json
  reviews/runtime-2/review.md, handoff.json
  final/contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html, handoff.json
```

## contract.hpp: the primary artifact

A normal C++ header, suitable for reading directly. Explain the contract at the declaration it governs, not only in a separate report. Include purpose, affected users/modules, units, ownership and lifetime, required alignment/placement if relevant, permitted contexts, workload/timing bounds or prerequisites, call order, output visibility, error/unsupported behavior, and what is deliberately not provided. Only use versioning/layout assertions where needed. Keep includes narrow and distinguish source-level C++ from the native C-callable ABI. No virtual class hierarchy, automatic ownership framework, per-sample guard or general metadata schema without a concrete use case. Provide plain structs, functions and constexpr expressions when sufficient. Source-level examples can compile without linking implementation functions.

Illustrative structure (not mandated types or function names):

```cpp
#pragma once
#include <cstdint>

// Purpose: state which use cases this contract covers.
// State the shared assumptions and units in a short comment.
// Declare only the necessary types and entry points.
// At each declaration: when called, inputs/outputs, lifetime,
// bounded work, visibility and meaningful failure semantics.
// Show an example in examples.cpp. No production implementation.
```

## README.md: readable design

- Goal and non-goals; what existing architecture it preserves.
- Where this contract is used, including the relevant modules and HAL or PC-tool boundaries.
- One small diagram and two or more concrete worked examples from PLAN.md; include normal and meaningful boundary/failure cases. Show what executes on which core/phase when relevant. State bytes, samples, time units and workload counts.
- Why each remaining choice exists, and what was removed/simplified. Point to deeper v1 research rather than repeating it.
- Dependencies and exact final predecessor versions, supported target profiles, open qualification questions and explicit implementation exclusions.

## analysis.md and review reports

First research pass: map actual use cases and relevant experiments, sources with pins/links, observed results and scope, assumptions, alternatives and decisions. Include external research if accessible; do not overfit to external designs. Record why a source is relevant or not, and its license if borrowing code. Review reports address specific declaration/use case, requested deletion or change, cost on planner and runtime, supporting evidence/estimate, severity and verdict. The Architect's responses.md maps material review points to changes or explicit rejections. DECISIONS.md preserves review outcomes and provenance (both v1 and v2 pins, reviewer commits), and succinct planner/runtime complexity deltas; final docs focus on the agreed contract rather than the history.

## examples.cpp and CHECKS.md

Use small compileable snippets with dummy data and only necessary contract dependencies. Show the real intended call shape, not an imaginary alternate API. Compile with the selected project C++ dialect (e.g. `c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp` when compatible). Record actual command, compiler/version, result and dependency pins. Check target ABI-relevant layouts with static assertions or cross-compilation where needed. No claim of timing qualification, executable provider or hardware pass from header checks. If a target/toolchain is unavailable, state the gap. Final gate needs actual checks and both reviewer approvals.

## Browser publication

One documentation index for all 12 contracts, using the existing Labs hosting and access pattern. Each final directory includes index.html, a self-contained/read-only presentation of the actual final header, README content, diagrams and examples. Embed escaped exact header source or generate the view from that source; provide a relative link to contract.hpp for viewing/downloading. Include version or content hash, reviewed commit/provenance and links to dependencies. A user should be able to inspect the header on a phone without opening a Git client. Use legible monospace with horizontal scroll only inside code, accessible navigation, concise prose, no external scripts/CDNs needed. Mark draft/qualification status accurately. Header and doc text must not diverge. Use a real top-left miniMIDI brand link returning to the Labs index according to labs/AGENTS.md. No live hardware, audio, private dispatch state or control endpoints.

The coordinator/Architect chooses the existing static host route or coordinates one read-only route with the host owner; do not provision three separate servers or alter authentication. Add/update the shared contract index after each accepted final page. Verify the actual served HTML, header link and exact content against the producing commit (including mobile layout, and offline file where practical). Record the real URL, revision and verification in CHECKS.md/handoff. A GitHub HTML source link alone is not a hosted Labs page. If publication is unavailable, report the blocker and hold final acceptance or obtain Jill's explicit scoped alternative. Never claim a page has been published without checking it.
