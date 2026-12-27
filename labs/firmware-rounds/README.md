# miniMIDI v2 — Firmware research rounds: coordinator handoff

[Queue and evidence through R203](../orchestration/rounds/FIRMWARE.md) · [Primary briefs](../orchestration/rounds/PLAN.md). Registered as R204–R284. Schedule offline work continuously after checking the required artifacts. Hardware needs separate authorization. Publish a verified hosted demo as each provider becomes usable.

The objective is to obtain independently tested, reusable components and explicit limits before assembling the final firmware. The programme covers **57 development units / 90 logical capabilities through 81 registered experiments**: 57 primary targets, 7 foundation splits, 5 HAL contracts, 9 physical qualifications and 3 small integration gates. There are 71 offline rounds and 10 conditional hardware rounds.

## Inputs

| File | Use |
| --- | --- |
| [Detailed round plan](miniMIDI_v2_lab_rounds_plan.md) | Registered scope, prerequisites, reuse leads, acceptance and handoffs for all 81 experiments |
| [Structured plan (JSON)](miniMIDI_v2_lab_rounds.json) | Import into a planning tool; stable FW IDs, requires/helpful edges, owners, resources, waves and acceptance |
| [Interactive explorer](miniMIDI_v2_lab_rounds_explorer.html) | Download and open locally in a browser to inspect dependencies and preview completion. It does not read or modify the live ledger. |
| [Current firmware architecture](../../firmware/architecture/README.md) | Current design baseline |
| [Module execution and timing](../../firmware/architecture/08-module-execution-and-timing.md) | Binding, SRAM, PB/RR/Callable, core allocation, budgets and qualification |
| [Binary module plan](../../firmware/inventory/07-binary-module-plan.md) | Primary ownership of the 90 capabilities and essential/optimal runtime dependencies |
| [Queue operating rules](../orchestration/rounds/README.md) | Authority, claims, concurrency, reservations and handoff rules |
| [Lab agent guidance](../AGENTS.md) | Existing lab responsibilities and verification requirements |

The registered plan retains the graph prepared against architecture commit `3a51b7210ce367162545fa09c0f0e715133535c8`. The architecture matched at upstream 603a5a2. The JSON ledger_id field maps each design ID to the primary queue. The `FW-*` IDs are design-plan identifiers, not claimable round IDs.

## Running the queue

Use primary rounds.py status, history, show and choices. Require compatible producer evidence before starting dependents. Retain the one-owner rule, four regular slots and separate equipment permissions. Update the primary map and run test_rounds.py after graph changes. Use FIRMWARE-STOP to halt firmware scheduling.

## Initial execution sequence

Start with **FW-T05 — minimal experiment contract and deterministic test runner** (suggested owner: Probe Hub). Keep this deliberately small: versioned headers, 32-frame clock, dummy PB/RR/Callable entries, golden trace comparator and result template. Do not turn the fixture into an entire firmware framework.

When its acceptance and handoff are verified, the recommended first parallel wave is:

| Registered round | Owner | Output |
| --- | --- | --- |
| FW-E02-MEM | audio-buffers | Shared arenas and circular buffer contract |
| FW-T02 | dsp-vm | Native compilation and package metadata |
| FW-T01 | stack-boot | Configuration compiler/schema |
| FW-HAL-COMM | usb-descriptors | Communication stream contract |

These are alternatives subject to live ownership, prerequisite and authorization checks, not pre-reserved assignments. FW-E02-CLOCK, FW-HAL-CONTROL, FW-HAL-PIXEL and FW-E08 provide additional ready work. There is no global wave barrier; the JSON requires graph determines individual eligibility. Next prioritize scheduler, asynchronous queues, offline linker, target-code audit, prepared loader, one synth, one binding library, one panel and prefetch. Keep optional work optional and isolate physical qualification from ordinary PC-first development.

## Engineering expectations

- A round investigates one declared architectural or behavioral question. Reuse previous implementations and preserve licenses; publish a reusable provider, not a second monolithic player.
- Use the common contracts and native PC fixtures first, then WASM and relevant cross-build/emulation. Use actual implementation code for visual demonstrations. Record explicit workload bounds and transitive SRAM placement for PB entries; bounded synchronous return for callable and RR steps.
- Separate a measured execution maximum, emulator instruction count and a justified WCET bound. Do not admit an unqualified strict real-time configuration. Keep actual hardware tests in their separately assigned rounds.
- Keep speakers and microphones off for ordinary digital tests. Follow the [bench rules](../environment/BENCH.md) and existing lab ownership. The shared orchestration rules remain in force.
