# Diagnostics and logging lab

**Status:** Brief only; no lab implementation or verification yet.  
**Owned directory:** `labs/diagnostics/`  
**Shared requirements:** [../AGENTS.md](../AGENTS.md)

## Objective

Recover useful logging, filtering and target/sink concepts as a bounded C++ diagnostics library. Demonstrate what happens when producers are faster than sinks, a sink fails, or the system is degraded. Diagnostics should expose failure without becoming an unbounded source of work or memory use.

## Legacy evidence and starting points

Baseline: original miniMIDI commit `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`.

- [mod_Stdio.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Stdio.h) and [mod_Stdio.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Stdio.cpp): log levels/channels, target abstractions, buffering and related diagnostic helpers to audit.
- [App.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/App.cpp): a temporary startup log target, registration/unregistration and teardown. Inspect actual flush behavior before claiming boot logs are preserved.
- [module.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/module.h): legacy module context to remove from the standalone library where unnecessary.

## Scope and boundaries

Define typed records, severity/channel filtering, sink registration, bounded buffering, ordering, drop accounting and explicit drain/flush semantics. Separate record capture from expensive formatting and I/O. Inject timestamps and sinks; do not depend on global stdio or the application singleton.

Provide a small bounded producer profile suitable for timing-sensitive code and a richer host inspection profile. Specify record ownership, payload limits, truncation policy, sink lifetimes, reentrancy and supported producer/consumer concurrency. A simulation of multiple producers does not establish a correct lock-free implementation.

Define behavior for slow/failing sinks, queue exhaustion, recursive logging and shutdown. Explore a minimal degraded/fatal reporting path, but do not claim crash-safe output without analyzing its allocations, locks and platform dependencies. Fatal-path tests must not terminate the browser unexpectedly.

This lab is not the BIOS, product UI, telemetry service or a mandatory framework for other labs. Other agents may use simple local callbacks or their preferred test logging. Physical UART, USB CDC and display drivers remain adapters.

## First working slice

Capture fixed-capacity records, filter them to two mock sinks, deliberately stall one sink, and expose the documented overflow policy and counters. Verify the trace natively and in a WASM timeline. Add reset/shutdown and reentrant-sink failures before broadening functionality.

## Web workbench

Show records, filters, sink routing, queue occupancy, dropped/truncated counts and delivery timestamps. Provide controls for emission rate, capacity, slow/failing sinks, recursive logging attempts and shutdown. Export the configuration, seeded input schedule and expected trace for headless replay.

## Acceptance checks

- Filtering combinations, exact ordering, payload limits, truncation and timestamp behavior.
- Queue wrap/full/empty, rate bursts, slow sinks, disconnected sinks and explicit loss accounting.
- Register/unregister while records are pending, with tested lifetime/ownership rules.
- Reentrant callbacks and failure reporting do not create infinite logging loops or deadlock in the supported model.
- Flush/drain/shutdown have documented bounded outcomes; no false claim that discarded records were delivered.
- Exact native/WASM record and counter parity for deterministic fixtures.
- Allocation/cost evidence for the bounded capture path; concurrency tests and appropriate race checking if concurrent operation is claimed.
- Simulated degraded/fatal paths with a documented target-specific validation gap.

## Pico handoff and completion

Document fixed memory use, interrupt-safe versus thread/main-loop-only APIs, synchronization strategy, sink-adapter contracts and work limits. Keep formatting and physical output outside real-time callbacks. List assumptions for startup and fatal contexts without changing v2 boot ownership. Apply the shared completion requirements and explain which legacy diagnostic abstractions are worth retaining.
