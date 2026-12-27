# R254 · FW-E05 · Stack Boot

Can one controller prepare three isolated flashless workers and recover one without rewriting the other two? Offline functional pass. [Inspect the fault traces](https://ai.dweomyr.it/minimidi/stack-boot/r254.html). The browser scrubs actual captured emulator runs. No hardware commands.

## Import for FW-Q09 and FW-G02

Run bash check.sh in this folder with staged siblings under BASE (default /mnt/data/Firmware), GCC, Arm GNU 12.2, Python 3.10+ and Unicorn 2.1.4 on PYTHONPATH. Run node browser.cjs with Playwright for the hosted origin. The script checks pinned manifests, builds a native controller shim and freestanding SRAM stage, runs 24 isolated processes and compares all rows byte-for-byte to trace.json. See evidence.txt. REVISION and SHA256SUMS identify the staged handoff.

Use controller.Controller(identity, nodes, record) once per serialized controller process. replay.py loads identity.c via ctypes. R205 commissions the simulated flash-equipped owner using a resident serial record, and R217 issues and retires worker generations. Nodes maps slots 1..3 to adapter.Worker instances with unique UID tokens. Supply a synchronous record(slot,operation,detail) observer. plans.json selects the three pinned R234 image files, common epoch 7 and initial frame zero. deploy(epoch) prepares all before releasing any ready workers. Independent healthy paths may start without a failed peer. No cross-worker dependency model.

- prepare(slot) withdraws the old ticket before halt, resets a private M33 machine, transfers and verifies stage and plan, then executes R236 copy/zero/bind/init/connect from SRAM. Only ready workers obtain a ticket. start(slot,epoch,frame) releases a prepared worker on an aligned boundary. Only reload the affected slot. Treat any adapter IOError as invalid until fresh preparation. A failed halt does not prove that the old machine stopped.
- block(slot,generation,epoch,frame,event) accepts only the expected ticket and frame. Supply 0, 144 or 128 for the local R213 note fixture. Runtime uses local fw_block data and executes the installed entry. No SWD callback during playback. This in-memory input substitutes for TDM. It proves neither bus timing nor physical isolation.
- Fault cases cover cold readback corruption, halt, reset, copy, verification, stage, init and start refusal on each slot. Tests compare unaffected CPU RAM digests and control counts across the failed attempt and retry, check both continuing streams against the Pulse golden and rejoin at frame 96 with a fresh attack. No skipped event replay. SWD counts are logical requests, not wire transactions.

Architecture 3a51b72 and plan 603a5a2. R205 1c984d0cc18a, R217 9b30454c0c7e and R236 3967d3744c01. R236 encoder and emulator layout reused with R207 arena, R234 images and R213 samples. R123 unaffected phrase, R126 worker isolation and R44 staged verification informed these checks.

Three independent address spaces, 780-byte stage per worker, 1140-byte plan and 13 × 64-byte image arena. Each emulated entry has a 50000 instruction guard, not a timing bound. The Python controller, mock ROM, SWD transaction model and local runtime calls are software fixtures. No physical debug sequence, multicore release, bandwidth, strict timing, PSRAM, real TDM, flash write or target qualification. No existing player changed.
