# Skills for miniMIDI Labs

Optional tools for independent agents, not another factory. The lab's BRIEF.md defines the full deliverable. Use relevant skills without introducing mandatory planning or test gates, changing other labs, pushing to GitHub, or accessing the Pico without authorization.

## Install and discover

From the host, in `labs/environment/`:

```sh
git pull
./labs.sh skills
```

All lab sessions share `/home/agent/.agents/skills/` in the persistent container. No rebuild or restart is normally necessary. Codex automatically detects changes ([official skills documentation](https://developers.openai.com/codex/skills)); the agent can also read a skill's SKILL.md directly. If discovery still fails, finish the active turn and restart Codex or open a fresh session; preserve worktrees and commits.

Tell an existing agent: "Discover the skills in /home/agent/.agents/skills and use the relevant ones when useful. Continue the full current experiment."

Use `$skill-name` in a Codex prompt, or ask by name and path if the mobile client has no skill picker.

## Quick reference

| Skill | Use it for | Example prompt |
| --- | --- | --- |
| [grill-me](https://github.com/mattpocock/skills) | Explore a design through questions | `$grill-me` Challenge my VM instruction-set choices. |
| grill-with-docs | Explore choices and document the reasoning | `$grill-with-docs` Discuss audio clock ownership. |
| sharpen | Deepen a task without enlarging it | `$sharpen` Complete the legacy DSP VM. |
| codebase-design | Small public interfaces and reusable modules | `$codebase-design` Review the sample-block API. |
| why | Recover design rationale from history | `$why` Why did the original VM use 16-bit opcodes? |
| research | Check primary sources | `$research` Investigate USB full-speed packet scheduling. |
| diagnosing-bugs | Reproduce and isolate a difficult bug | `$diagnosing-bugs` Find the audio underrun cause. |
| benchmark-checklist | Check performance measurements and limitations | `$benchmark-checklist` Validate VM throughput on PC and Pico. |
| principle-never-block-on-the-human | Proceed on reversible engineering decisions | Apply this principle while completing the brief. |
| principle-outcome-oriented-execution | Reach the intended end state during a rewrite | Use this principle to complete the migration without temporary compatibility layers. |
| principle-prove-it-works | Verify actual outputs and behavior | Use this principle to demonstrate USB MIDI echo on every cable. |
| principle-separate-before-serializing-shared-state | Design concurrent writers and ownership | Apply this principle to audio buffer ownership. |
| ponytail | Reuse existing code and avoid overengineering | `$ponytail` Simplify this implementation without cutting scope. |
| visual-explainer | HTML diagrams and interactive technical explanations | `$visual-explainer` Show the VM execution and registers. |
| playwright-interactive | Exercise actual browser workbenches | `$playwright-interactive` Check the waveform controls and output. |
| ketchup | Quick progress and decisions from an existing session | `$ketchup` What changed since my last message? |
| handoff | Preserve context for another session | `$handoff` Capture the current state and remaining work. |
| retro | Improve the development environment after a session | `$retro` What slowed this experiment down? |
| teach | Understand concepts through interactive lessons | `$teach` Explain the fixed-point filtering implementation. |

Supporting skills: grilling, domain-modeling, writing-for-agents (Matt Pocock), and bro (PStack, used by ketchup). 23 folders total, including these four helpers.

## Sources and compatibility

- [Matt Pocock's skills](https://github.com/mattpocock/skills)
- [Lauren Tan's PStack](https://github.com/cursor/plugins/tree/main/pstack): eight standalone skills and the bro helper, not poteto-mode or its orchestration.
- [Visual Explainer](https://github.com/nicobailon/visual-explainer), [Ponytail](https://github.com/DietrichGebert/ponytail), [Playwright Interactive](https://github.com/openai/skills/tree/main/skills/.curated/playwright-interactive).

The [installer](environment/install-skills.py) pins upstream commits and preserves existing folders. PStack's explicit-invocation preference is mapped to Codex metadata for newly installed PStack skills. Other agents' instructions are not changed. Some upstream skills refer to another harness's tools: read helper files directly, substitute Codex tools, use Visual Explainer or Mermaid instead of an unavailable visualize command, and use local Git history for why (no remote PR required). Playwright Interactive needs js_repl; normal Playwright scripts are a fallback. Do not start unauthorized hardware work just to prove a result. PC/WASM benchmarks do not establish Pico timing.

No automatic upstream updates, external posting, or workflow enforcement.
