# Parser, grammar and regex engine

> **Parked.** Preserved for reference. See the [active assignments](../README.md#experiments).

**Goal:** complete and consolidate Jill's parsing experiments into understandable C++ tools that can support the original configuration and packing use cases. Follow [shared guidance](../AGENTS.md).

## Original work

Read [src/ast](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/ast), particularly `ast.h`, `ast_char.h`, `ast_grammar.h`, `grammar.gram`, `regex.h`, `replace.h` and their helpers. [todo.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md) supplies unfinished design notes. Explore the different generations and history; preserve useful ideas rather than assuming a clean rewrite is preferable.

## Full experiment

Develop parsing primitives, grammar representation/loading, captures and trees, source locations, useful diagnostics, tracing, regex matching and replacement/transformation facilities. Recover the grammar-description and self-parsing experiments where useful. Choose a coherent API and supported semantics; make recursion, backtracking and resource behavior understandable rather than leaving accidental hangs.

The web workbench should edit grammars and input, inspect trees/captures/spans, explore matching and replacement, and show why a parse succeeds or fails. Include realistic examples drawn from the existing language/packing work as well as small teaching examples.

Test across the supported features, combinations and significant malformed/pathological inputs. Use measurements to investigate actual performance concerns, not as a reason to stall broad implementation. Explain how the engine works, which old abstractions survived and how to extend it. Keep PC/WASM operation and an embedded-appropriate profile in view. A single fixed grammar or expression parser is not the full experiment.
