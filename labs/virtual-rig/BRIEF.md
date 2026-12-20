# Virtual Rig

**Browser module · R10 · port 8106 · `/minimidi/virtual-rig/`**

[Play the integrated workbench](README.md) · [Original three tabs](R10.md) · [R10 timing and disconnect results](docs/results.md)

Connect three independent pages on the same origin through a SharedWorker. Expose named MIDI ports, discovery, cable editing, ordered timestamps, tracing and cleanup on disconnect. Keep audio rendering local to each page.

Review GridPico’s connections and `api/local-router.md`. A test controller can stand in for [APC Emulator](../apc-emulator/BRIEF.md). See [R10 in the round plan](../orchestration/rounds/PLAN.md) for note and feedback replay, reconnecting mid-chord, jitter and background tabs. See [R21](r21/README.md) for the separate offline WASM stack rehearsal. See [R11](r11/README.md) for separate local browsers using WebSocket and simulated Web MIDI ports.

Follow the [shared guidance](../AGENTS.md). Use the same origin for all tabs even when the labs have different backend ports.
