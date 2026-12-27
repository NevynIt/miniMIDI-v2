# R270 · FW-T03-TIME v1

[Timing admission](https://ai.dweomyr.it/minimidi/virtual-rig/r270/) · Can two pinned allocations meet a declared 32-frame synthetic budget and a bounded panel service interval? Both pass the fixture. Neither qualifies for strict physical use.

## Import for FW-T04

Use `import {assess} from './admission.mjs'` and call `assess(inputs, profile)` with the trusted inputs.json and a JSON object following schema.json. The schema covers shape. The validator also checks the image, node, clock, dependencies, memory, reservations and lead. Use only inputs from prepare.mjs, never a caller-provided allocation or audit. Treat an exception, failed preparation or accepted=false as refusal. accepted=true permits offline simulation only. strict and physical remain false. Never use this report to authorize a target.

Run `node cli.mjs profile.json` or pipe JSON to `node cli.mjs`. Success exits 0. For a clean golden replay run `bash check.sh` with Node 22, Python 3, sha256sum and sibling exports under /mnt/data/Firmware (or BASE). Run `node browser.cjs` with local Playwright against the existing Virtual Rig service. The standalone index.html embeds the same provider and fixture. The hosted build mounts it from build/r270/index.html with the sibling r11 server changes. No audio, storage API or hardware needed.

## Evidence chain

- R253 30307e95ef720f4efd126aef3b7dbb65775ebf77. Reallocate nodes.json, compare complete ALLOC/1 golden, resolve R234 linked JSON hashes and join by node, image and entry. Alpha uses Cortex-M0+ and Delta Cortex-M33. Both have a panel RR on core 0 and Pulse PB on core 1. Bus and panel are synthetic declarations.
- R252 6dde7bdef5257bcc2f19ed41d1a6ebd628c310ff. Check manifest and golden hashes, R234 provider, base, image, 101 observed counts per target and peak trace. Maxima 1818 and 1308 instructions, conservative instruction caps 5280 and 4236. cycle_bound is null. No instruction-to-cycle conversion. The audit covers one initialized 32-frame block, one gate, one port, 0–4 events. It does not bound every state across a sustained performance.
- R214 255a7591ce2cd9b9046bf023bbebdaa571d5e00c. Replay the pinned WASM scheduler against its 40 golden rows. Returning PB overrun defers a turn without losing the cursor. Exact deadline 1000 passes, 1001 misses. Those ticks are independent of this profile. SHA-256 pins include the scheduler sources, WASM and CSV. Prior R16 and R35 measurements are workload examples only.

## Model and boundaries

Each example assumes 150 MHz, 48 kHz, no drift outside declared jitter, jobs ready at block start and one deadline at block end. Integer period is floor(hz × 32 / rate). Each core reserves PB, RR, mandatory service, IRQ, contention, dispatch and margin separately. The sum must fit. Each synchronous Callable dependency has 1–32 calls per parent. Costs are exclusive self cycles plus recursively charged calls, once per invocation on the caller's core. The synthetic timing overlay models bus as a bounded reentrant SRAM helper. Panel is an initialization dependency of voice, never a synchronous callee. Voice and all synchronous PB callees require SRAM. Delta's panel PSRAM is allowed only as a bounded RR path with access cost included. These are assumptions, not a proof of transitive placement or bus behavior.

PB sum is 53000 on core 1. Maximum RR turn is 23000 on core 0. The sample reserves 80000 and 50000 total respectively. Panel worst service lead is (RR turns + total deferred blocks + one completion block) × 32 + queue wait + jitter, in frames. One eligible turn, one deferred block, 32 wait frames and 8 jitter frames need 136. A declared deferral limit must cover the whole interval. Repeated faults or unbounded queueing invalidate the assumption. See evidence.txt for exact equality, one-cycle excess, invalid callees, memory, interference, lead and other refusal tests. browser.txt covers both nodes and interactive decisions.

This is host-side analysis only. No added runtime code, target stack, heap or timing measurement. Before strict admission, qualify the final linked workload, callable and SRAM closure including scheduler helpers, DMA and IRQ interference, oscillator tolerance, queue and service guarantees, and individual release constraints. Shared scheduling and rendering checks remain provisional. MIT notices in LICENSE and producer exports.
