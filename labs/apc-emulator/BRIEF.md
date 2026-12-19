# APC Emulator

**Browser module · R09 · port 8103 · `/minimidi/apc-emulator/`**

[Embed and verify](README.md) · [Two independent controllers](example.html) · [MIDI monitor](web/index.html)

Build an embeddable APC Key 25 with a standalone HTML example. Cover the keybed, 40 pads, knobs, buttons, modifiers and transport. Keep MIDI output separate from incoming LED feedback and preserve port IDs. The example must work without Studio, a server or a physical controller.

Start with GridPico’s `web/apc`, `api/browser-midi.md` and MIT notice. See [R09 in the round plan](../orchestration/rounds/PLAN.md) for two independent instances, input handling, release on focus loss and repeatable feedback checks. [Virtual Rig](../virtual-rig/BRIEF.md) can later connect the ports across tabs.

Follow the [shared guidance](../AGENTS.md). Keep the existing Studio APC example available separately.
