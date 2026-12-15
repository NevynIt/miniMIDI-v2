# Parser, grammar and regex lab

**Status:** Brief only; no lab implementation or verification yet.  
**Owned directory:** `labs/parser-engine/`  
**Shared requirements:** [../AGENTS.md](../AGENTS.md)

## Objective

Extract the useful ideas from the legacy parsing experiments into a small, explainable C++ parsing component. Determine whether maintaining a custom engine is worthwhile, and make parser behavior and costs visible. A reasoned redesign is preferable to preserving every generation of the original abstractions.

## Legacy evidence and starting points

Baseline: original miniMIDI commit `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`.

- [grammar.gram](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/ast/grammar.gram): a grammar-description experiment with sequences, alternatives, repetition, decorators, regex and transformations.
- [ast.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/ast/ast.h), [ast_char.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/ast/ast_char.h), and [ast_grammar.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/ast/ast_grammar.h): implementation starting points to audit.
- [regex.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/ast/regex.h), [replace.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/ast/replace.h), and [todo.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md): matching/replacement work and unfinished parser-design ideas.

Historical self-parsing or testing notes are leads to reproduce, not a substitute for a fresh test suite.

## Scope and boundaries

Specify a minimal grammar model covering literals/tokens, sequences, alternatives, repetition, captures and source spans. Define choice/backtracking semantics, whitespace handling, end-of-input, errors and limits. Decide explicitly whether the first version is byte-oriented or Unicode-aware.

Provide a structured result and an optional trace that can explain success and failure. Define behavior for empty matches, zero-progress repetition, recursive grammars and left recursion; reject unsupported cases instead of hanging. Measure stack depth, memory and work on adversarial input.

Add a documented regex/replacement subset only where it supports the experiment. Do not promise PCRE compatibility, arbitrary grammar compilation, unbounded backtracking or a general compiler framework. Compare a simpler custom design or a suitable existing dependency if that materially reduces complexity, documenting licensing and tradeoffs.

This lab owns generic parsing primitives and their exploration tools. Configuration-package semantics and Lua binary-field semantics belong to their respective labs. No compiler or Lua integration is required to start.

## First working slice

Parse a tiny expression or record grammar into a structured tree with source spans and an error position. Build native golden tests and a WASM grammar/input workbench. Add trace visualization and a deliberately pathological zero-progress/recursive case with a bounded outcome.

## Web workbench

Show grammar, input, parse tree, highlighted spans, captures, failure locations, trace and resource counters. Allow switching between success and malformed examples, limiting steps/depth, and exporting cases for native replay. If grammar editing is not yet supported, label the fixed grammar honestly rather than presenting a nonfunctional editor.

## Acceptance checks

- Positive and negative fixtures with exact trees, captures, consumed lengths and error positions.
- Empty input, ambiguous alternatives, nested repetition, malformed escapes and end-of-input behavior.
- Empty-match repetition, recursive cycles and deep nesting cannot cause unbounded execution in the supported profile.
- Regex/replacement tests match the declared subset; unsupported syntax yields explicit errors.
- Seeded mutation/fuzz tests, sanitizer runs and independently checked examples.
- Native/WASM agreement for trees, spans, errors and deterministic trace data.
- Benchmarks for successful, failing and adversarial inputs, not only favorable examples.

## Pico handoff and completion

Document an allocation strategy, optional arena or fixed-capacity mode where useful, recursion/work limits, and what belongs on the host rather than the embedded target. Keep tracing optional so it does not dictate runtime memory. Explain which legacy concepts survived, which were dropped, and why. Apply the shared completion requirements without requiring a self-hosting grammar as a completion gate.
