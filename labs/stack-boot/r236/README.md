# R236 · FW-E02-LOAD · Stack Boot

Can a stopped loader consume prepared Pulse images at either address with no relocation or discovery? Functional pass. [Scrub the recorded Arm runs](https://ai.dweomyr.it/minimidi/stack-boot/r236.html). Selecting a placement displays its actual golden trace. No browser synthesis.

## Import

Use loader.h and loader.c with R207 memory.c and memory.h plus R204/include. Compile little-endian Arm C11 with GCC, Thumb and -ffreestanding. The small fixed profile consumes trusted R234 Pulse LINK/1 images only. On the host run

    python3 encode.py /mnt/data/Firmware/R234/out/cortex-m33-context-20001000.json pulse.bin

Copy the 1140 bytes into an aligned plan236. Keep it immutable, separate from the arena, through stop. Only use previously verified producer bytes. Structural checks are not authentication or validation of executable instructions. Supply a zero-initialized instance236, an exclusive initialized R207 mm_arena whose next cell address equals target, and the platform CPU tag (6 M0+, 8 M33). Never derive the expected CPU from untrusted input. No dynamic linker, allocation search or solver.

1. prepare236(instance, plan, arena, target, cpu) checks order, ABI, address, spans, Thumb entries and binding before reservation. It reserves whole cells, copies five regions, zeros BSS, context and ports, then binds A for table mode. Direct is prewired. Check OK236 after each step.
2. advance236(instance, INIT236) executes init213. Advance to CONNECTED236 to validate the prepared connection, then LIVE236 to publish locally. Start is a gate, no separate start symbol exists. The caller owns executable RAM, instruction coherence, serialization and scheduler publication.
3. run236(instance, block) dispatches port234 for a valid R204 block with 32 frames and up to four events. Zero means no successful block. At a quiescent boundary route236(instance, 1) selects B, 0 selects A. Only context mode allows changes. Neither IRQ nor concurrent access is supported.
4. Quiesce before advancing to STOPPED236. This calls stop213 and clears both sinks. Retire the instance. Reclaim the arena only after all users stop. No hot replacement.

## Replay and evidence

Run bash check.sh in this folder with staged siblings under BASE (default /mnt/data/Firmware), GCC, Arm GNU 12.2, Python 3 and Unicorn 2.1.4 on PYTHONPATH. Run node browser.cjs with Playwright for the hosted origin. See evidence.txt and golden.json. The script checks staged hashes. Architecture 3a51b72 and plan 603a5a2. R207 86442b88bbe4343264970956275af80274d29577 supplies reservation. R234 0f82d7eb67d49d072576e352d1dfa8eb40f2cae1 supplies eight prepared images and the call convention adapted from check.py. R213 5da3a0b6a82b13512d4db3f404324a6fb714a1c7 supplies 128 golden samples. R204 1ce55d19b137 supplies the clock. R17 and R35/36 informed writable state and lifetime checks. No prior timing transfers.

Native HOST236 tests substitute the address mapping and omit Arm calls. They check a short arena, CPU mismatch, overlap and order. Unicorn executes both loader and payload on M0+ and M33 at 0x20001000 and 0x20018000. Wrong version and overlap leave poisoned RAM unchanged. Tests check writable data, zero state, four calls to the linked envelope import, exact samples, unchanged inactive sink, writable block counter, stop clearing and closed dispatch. Shared code means the prelinked envelope within one image, no inter-image sharing claim.

The loader checks up to ten spans and 45 pairs, reserves at most 16 cells for 1024 bytes (13 cells here), and uses no heap. One instance per image. Size output includes linked arena routines and excludes the loaded image, caller, stack and fixture. Emulation call cutoff 50000 instructions is a harness guard only. No timing, hardware, complete SRAM closure or strict deployment qualification. Staged REVISION and SHA256SUMS pin the handoff.
