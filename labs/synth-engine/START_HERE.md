# Agent assignment: complete the synth experiment

> **Retired as an independent lab.** Preserved for reference. See the [active assignments](../README.md#experiments).

Read `labs/AGENTS.md` and `labs/synth-engine/BRIEF.md`, then take ownership of the full synth lab. Build on Jill's existing code and concepts as far as useful; complete missing pieces and scale up the experiment so it is understandable, playable and extensible.

Use the starter where it saves work:

```sh
python3 labs/tools/new_lab.py synth-engine --apply
```

Preserve existing work if the lab is already initialized. Adapt or repair the template/build tools as needed, but do not make exhaustive starter validation a prerequisite. Choose your architecture and implementation order; no fixed milestones or approval sequence are required.

Deliver the breadth in the brief: generators, harmonic/formant synthesis, envelopes, modulation, filters, voices and instruments, exposed through the real C++ engine in a useful browser workbench. Reuse local legacy helpers rather than waiting for other labs. Test meaningful behavior as capabilities grow and explain important decisions and remaining gaps.

The assignment is the completed experiment, not just the first working oscillator. Keep supporting scaffolding changes reusable and unrelated firmware/hardware untouched.
