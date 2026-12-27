# R255 · FW-E09 · Stack Boot

Can a resident owner switch two installed plans sharing executable memory without a runtime linker or live overwrite? Functional pass. [Inspect the captured Cortex-M33 transitions](https://ai.dweomyr.it/minimidi/stack-boot/r255.html). The same Pulse performance uses distinct context and direct port implementations at 0x20001000. The demo shows the first 12 hex digits of the port SHA-256, with full byte comparisons in replay.py.

## Import for FW-G01

Compile manager.c and manager.h as C11 alongside R214 scheduler.c, R236 loader.c and R207 memory.c. Include their directories plus R204/include and R206. See check.sh. No target Python or relocation. pack.py is a build-time example using R236 encode.py to embed reviewed R234 LINK/1 images. Supply a trusted immutable array of up to eight installed255 records. Keep all plans outside the reused arena and alive for the full session. The fixture uses IDs 1 context, 2 direct, 3 incompatible M0+ and 99 absent.

Zero initialize manager255 at a stable address, assign cfg once as in demo.c. Supply exclusive aligned executable storage at the configured base, a monotonic timer and CPU tag 8 for this fixture. Call command_255 and check OK255 after each step.

1. SELECT255 takes a nonzero ID. Selection during playback changes only the pending reference. A failed selection cancels pending intent. Duplicate or incompatible records return WRONG255 and absent IDs return MISSING255.
2. STOP255 retires the current live plan through R236 and clears the sinks. Skip this step at cold start. Serialize all commands and dispatch on one owner, with external readers, DMA and other cores already quiesced before teardown. No concurrent access or interrupt safety claim.
3. LOAD255 requires Empty or Stopped and a pending record. Only here is the dedicated arena reused. INIT255 then READY255 initialize and connect the prepared port.
4. START255 takes a frame_tick with a strictly increasing positive epoch and aligned absolute frame at 48 kHz, 32 frames. Retry rejected starts from Ready. Epoch wrap requires full retirement. The owner supplies the tick at the agreed boundary. Call dispatch255 once per block with at most four ordered events. A zero return refuses dispatch. On success check trace.word[0] for 32, and inspect over and miss. Never bypass the manager gate. There is one active PB on lane 0. Lane 1 is empty.

## Reproduction and limits

Run bash check.sh and node browser.cjs in this folder. Requires staged siblings at BASE (default /mnt/data/Firmware), GCC, Arm GNU 12.2 with newlib, Python 3.10+ and Unicorn 2.1.4 on PYTHONPATH. Browser test uses Playwright and the existing Stack Boot server. actions.txt columns are op (enum order, 6 dispatch), ID, epoch, frame. golden.csv columns are result, R236 phase, loaded ID, pending ID, epoch, scheduler next frame. The native HOST236 control replay omits Arm calls. The emulated M33 run checks the same oracle, including stale dispatch, premature start, unaligned frame, wrong CPU, missing ID and live load. It compares nine actual blocks with R213 PCM, monitors writes into executable sections even during stop, and verifies state and sinks clear. Context returns at epoch 3 frame 128. No stale trace is used for a rejected block.

Manager 640 bytes on M33. Dedicated 13 × 64 byte arena. Each installed plan occupies 1140 bytes. The linked demo size in evidence.txt includes fixture catalog and providers, excludes arena and stack. One selection scans at most eight entries. No heap, retries or waits inside manager. R236 bounds apply to preparation and R214 to dispatch. Timing uses a counter double with illustrative 100/80/20 ticks period/PB/margin. No WCET, physical timing, stack closure, hardware admission or persistent installation claim.

Baseline 603a5a2, architecture 3a51b72. Pinned R214 255a7591ce2cd9b9046bf023bbebdaa571d5e00c scheduler sources compared to Git and hashed in pins. R236 3967d3744c01f17bd3d50999df1ef142b679d5d1 loader and transitive manifests verified. R44 stopped replacement, R123 generation fencing and R184 prepared selection informed the lifecycle. No previous hardware results transferred. Stage contains REVISION and SHA256SUMS.
