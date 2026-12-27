# miniMIDI v2 · Contract Design Labs

**Required for every stage** — [Usable C++ API and executable acceptance tests](USABILITY.md). This governs design and review.

**Coordinator entry point.** Read this first. This campaign defines the production-oriented contracts before implementing more modules. The completed R204–R284 research reports are evidence, not requirements imposed by their prototype implementations.

## Objective and governing decisions

Make the planner simple by making modules uniform, and make runtime execution simple and cheap. **Simplicity is a requirement.** Every public field, interface, variant and runtime operation needs a concrete reason. Keep the existing five software and five HAL families, 32-frame PB jobs, bounded RR/callable entries, prepared offline configuration/linking, SRAM-only baseline PB path, native shared code and independent contexts. Prefer direct shared buffers, deterministic local order, and simple time-window handoffs to compulsory leases. Use asynchronous HAL/DMA range transfers rather than per-cell polling. Evaluate Lua-only suspension/resumption and native 4-bit SD as bounded options; neither is an established physical capability. See [architecture](../../firmware/architecture/README.md), [timing](../../firmware/architecture/08-module-execution-and-timing.md) and [package catalogue](../../firmware/inventory/07-binary-module-plan.md). When the agreed refinements differ from existing lab interfaces, the refinements guide the design. Explicitly flag any proposed architectural change for Jill.


## Current sequence

Keep D01 and D02 approved. R470 audits D03 first. D03R and D04R are separately versioned replacements, preserving old approvals until each new publication passes. Then resume D05–D12 and offline V01–04 and V08. Hardware remains excluded. The [stage graph](rounds.json) and primary ledger pin all providers.

Use four permanent Astra low seats and follow [workflow](WORKFLOW.md), [plan](PLAN.md), [five tests](USABILITY.md) and [deliverables](TEMPLATE.md). The Architect owns the generic API. The Consumer Engineer owns examples. Planner and Runtime reviewers assess the API independently. See the [published contracts](https://ai.dweomyr.it/minimidi/contracts/).

Run register.py --output NEW_DIRECTORY for a read-only registration preview and python3 -m unittest test_registration from this folder. Existing IDs and evidence are permanent.

## Contracts home

The [standalone site](web/) is the source for [Contracts in Labs](https://ai.dweomyr.it/minimidi/contracts/). Publish reviewed pages and their source downloads here. Keep prior versions available for compiled consumers. The catalogue checks the deployed directories on each visit. Add the approved page and downloads in its D01–D12 directory or use the ID with an R suffix for a replacement. The catalogue prefers a deployed replacement and keeps a placeholder for each unpublished contract.

The authenticated Labs homepage links directly to Contracts. The authenticated route proxies to port 8112 in Labs. The server reads `labs/contract-design/web/` directly from the primary checkout. Once the coordinator integrates an approved site update into the primary Labs checkout, the catalogue discovers it on the next visit. The Labs container starts the server, and the host forwards the loopback port using the same socket template as the other workbenches. The existing Labs identity policy applies to the whole subtree, including source downloads. The APC Emulator has no Contracts navigation or route.

Run the browser checks against the authenticated origin. For each linked contract, open its page, exercise Play, Mute and Stop with output muted, and compare downloads with the reviewed files.
