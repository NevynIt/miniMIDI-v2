# R252 · How much work can one Pulse block request?

[Scrub the hosted traces](https://ai.dweomyr.it/minimidi/dsp-vm/audit252.html). The browser rechecks captured counts, cut edges and calls with JavaScript and displays PC and memory events. CPU emulation runs offline in Python. No emulator or device API embedded in the page.

## Import and reproduce

From r252 run `bash check.sh` with Python 3, Unicorn 2.1.4 (set PYTHONPATH or reuse build-r132/tools), GNU Arm objdump and sha256sum. R234 defaults to /mnt/data/Firmware/R234. Its entire export is pinned by manifest digest, revision 0f82d7eb67d49d072576e352d1dfa8eb40f2cae1. See R234 and R213 5da3a0b6 for port.S and GCC 12.2.1 -Os Thumb soft ABI compiler recipe. Plan 603a5a2, architecture 3a51b72. R35 and R159 CPU-only workflow. No R208 required. Run node browser.cjs http://CONTAINER_IP:8101 with Playwright for muted hosted checks.

**Consumers** use out/report.json and out/IMAGE.json with golden.sha256. Schema miniMIDI.audit/1. Reject unknown versions, changed source manifest or nonmatching linked JSON SHA-256. cases is an ordered array of [hex MIDI triples, initial level, initial gate]. images keyed by R234 filename stem contains base, mode, CPU model target, counts parallel to cases, zero-based peak_case, observed maximum, conservative instruction_cap and per_function limits, cuts [from,to,max taken], calls [site,target], executed and reachable PC counts and unseen addresses. The matching trace has pcs in execution order, instructions, event count, stack bytes touched below initial SP and memory rows [zero-based instruction, R/W, absolute address, byte width, region]. Instructions are Unicorn code-hook observations. Data accesses are separate. All addresses decimal bytes. cycle_bound null and strict false are mandatory here. Never infer cycles from these counts.

## Reviewed scope

One PB invocation, initialized phase zero, 32 frames at 48 kHz, one gate, one port A, step one, 0–4 valid events, envelope 0–2048, no queue or heap. Four initial-state cases, sixteen homogeneous batches and all 81 length-four combinations of three message classes. 101 cases × eight exact images. Each starts independently. Hook checks fetch PC set, region and write permission for each access, returns, individual loops and calls. PCM, gate, phase, level, block counter and destination verified. No scheduler, peripherals, IRQ, bus contention or wall-clock inference.

| Target | Observed maximum | Instruction cap | PCs exercised | Stack touched in peak trace |
|---|---:|---:|---:|---:|
| M0+ code on M0 model | 1818 | 5280 | 152/152 | 180 B |
| M33 model | 1308 | 4236 | 119/122 | 176 B |

The pinned disassemblies admit one acyclic call chain port234 → pulse213 → envelope. Each call site lies outside the reviewed loops and is reached once for valid inputs. Cut the event body edge (at most four taken as the shared index advances), dry loop, envelope loop and copy loop (31 returns each). Each remaining per-function path is acyclic. A conservative count for each function is its reachable instruction count times one plus the sum of its local cut limits, then sum across functions. Each segment visits each PC at most once. This bound relies on the reviewed induction variables, correct stack returns, pinned machine code and caller preconditions. audit.py is specific to these instruction forms and layouts. Do not apply it to arbitrary binaries. Re-audit changed images.

Three M33 offsets were unvisited (+a2,+f8,+fa hex, conditional and rejection paths). Continuous Unicorn hooks on M33 skipped the increment at +96 after the conditional store sequence in mixed batches, exceeding the four-event limit. The harness stops before +f6 and executes that branch alone, counting it once before resuming. No register or code repairs. Treat these traces as model-specific. The M0 core approximates M0+ ISA only. SRAM closure includes R234 image 792/780 B, 24-byte borrowed block plus up to twelve event bytes, 256-byte stack window and synthetic return boundary. Actual callers, alignment and interrupts need independent qualification.

Negative tests inject decoded branch fixtures (unbounded self-edge, recursive call and indirect unknown target), excess workload, a 30-instruction watchdog and a real modified literal referencing mapped flash instead of SRAM. All rejected. No hardware deadline or justified cycle bound. Future MCU consumers replay shared render and recovery checks 4/5. No player behaviour changes.
