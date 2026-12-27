# R216 · FW-E03 · Stack Boot

Can a boot-only owner select a plan before a player exists and retire permanently? Functional pass. [Try the live C menu](https://ai.dweomyr.it/minimidi/stack-boot/r216.html). Choose Next, Press, Hand off, then Retry BIOS. The first OLED row changes before handoff. The interrupted display retains its last pixels. Only a new simulated boot replaces the owner.

## Import

Compile bios.c and bios.h with R205 boot205.c, R210 control.c and R211 pixel.c. Include R205, R210/include (including R204 fw.h), and R211. See check.sh. Plan 603a5a2, architecture 3a51b72 M07. Required pins are R205 1c984d0cc18ab6206818211adaa32f2046a5eda0, R210 93ae95b3a0d2fb03ee08f2106e7e8bd6fd964c52 and R211 7480455cbedfd19e9ccb270c073d218b3a5dfc24.

1. Keep a zeroed bios_owner outside the reclaimable allocation throughout this boot. After b205_boot with serial available and no partial line, pass bios_begin fresh bios_work storage, a nonzero control session or zero for serial only, and optional separate valid 32×8 OLED and 1×1 RGB output views. Use disjoint storage and serialize calls. No background thread, heap or player. The caller owns R205 and the display buffers.
2. Feed R210 reports on the 48 kHz 32-frame clock. Encoder 0 changes the menu by direction and button 0 down confirms. bios_line accepts a complete NUL-terminated next, prev, select, caps, status or url command. The first two items commission volatile stopped plan IDs 1 and 2 through R205. Diagnostics queries capabilities. Session loss leaves serial available. bios_tick services at most 32 OLED pixels and one RGB pixel. Finish display runs eight ticks. The displayed rectangles come from the R211 page buffer.
3. Once R205 is ready, call bios_handoff with a synchronous release callback. It commits the selected ID, disables further dispatch, cancels both queues, retires inputs and returns the allocation exactly once. Reuse it immediately. Retain the owner guard. The next consumer must acquire fresh input sessions and repaint. No actual player launches, automatic restart or physical DMA cancellation. Real drivers require prior external quiescence.

## Evidence

Run bash check.sh and node browser.cjs. Use BASE=/mnt/data/Firmware (default), GCC, Arm GNU, Emscripten clang, Node and Playwright. The latter checks the existing server. Manifest pins and staged hashes are verified. See evidence.txt for native allocation, WASM digest and Arm object sizes and static per-function stack estimates excluding dependencies. No timing or physical qualification.

actions.txt drives cold, bad header and serial-only resets (0–2), next/previous/down/up (3–6), tick/drain (7–8), handoff/retry (9–10), status/next/select/caps via serial (11–14), wrong session and disconnect (15–16). golden.txt compares native ASan/UBSan and browser-target WASM action, reply, retired, cursor, plan, releases, ticks, OLED progress, output checksum and failure flag. The fake release callback checks cancellation during a held press, then fills every working byte with 0xa5 and verifies it after each subsequent action. No other release target changed. Stage REVISION and SHA256SUMS identify the handoff.
