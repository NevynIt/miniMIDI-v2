# R268 · FW-P23 · Packet lab

[Hosted demo](https://ai.dweomyr.it/minimidi/virtual-rig/r268/) · Open build/index.html for fully offline use. Stage two edits and advance three times. Packet 2 sets level 77. Packet 1 arrives late and cannot overwrite it. Disconnect and preview the independent local player with sound enabled. The level is a test control, separate from preview volume.

## Import

Use room.h and room.c with R258 2f7194ca surface.c/h, R240 f6f72303 action.c/h and R209 d1f718a1 comm.c and include/mm_comm.h. See check.sh for the R204, R207 and R215 paths. pins binds all input manifests. R282 d1620168 supplies only the independent player WASM and preview helper. The local and guest roles follow R11, R167 and R182. No room server or socket is needed.

1. Initialize the L03 hub with a fresh epoch, bounded reducers and an arena. Reserve client 0 for local actions. Zero a room and dedicated mc_link. Call room_connect for client 1. See demo.c for a complete example.
2. Serialize all coordinator calls on one RR owner. Use room_send for a fake peer with an absolute value, delay in skipped turns (0–255) and NORMAL, LOSS or TWICE. A full queue returns BUSY without advancing the sequence. A queued send means admission to the wire only.
3. Call room_step once per scheduled turn even while detached. It decrements up to four delays, selects the oldest ready packet, shifts at most three entries, performs at most one RX delivery and one hub retirement, then one synchronous remote snapshot when online. TWICE keeps the packet for one more turn. Loss consumes a turn. Inspect received and retired separately. A queued intent can still retire stale or offline. Refresh the local view after stepping.
4. Quiesce the byte link before room_leave or room_connect. Reconnection refreshes state and rotates the ticket. Simulated in-flight packets survive so old-ticket rejection is exercised at reception. L03 checks admitted work again at retirement. Within a ticket the sequence strictly increases at admission. Gaps are allowed, late or repeated numbers are refused. This policy suits absolute edits. It does not guarantee delivery of note edges or delta commands. No automatic retries.

## Acceptance

Run bash check.sh and node browser.cjs. Set FIRMWARE to relocate the sibling R directories. Tools are GCC with ASan/UBSan, emsdk clang, Arm GCC, Python, Node and Playwright Chromium. Hosted browser verification uses the existing Virtual Rig service on port 8106 with the accompanying r11 routes and build/index.html installed under build/r268/index.html. The offline pass disables networking. Both disconnect audio output.

Native and WASM match golden.csv for 36 operations. actions.txt contains opcode and level. Opcodes 0–8 are turn, send, delay two, loss, twice, leave, connect, local submit and invalid delay. CSV adds return status, wire depth, online, ticket, arriving sequence, drop flag, retirement status, retired client and sequence, local revision and level, remote revision and level, room bytes. Status values follow R240 action.h. Tests include saturation, reordered edits, stale revisions, loss, duplicate, offline local edit, reconnect with delayed and admitted work, and invalid delay. Final revision 6 holds level 52.

parity.cjs renders a standalone nonzero 48 kHz R282 stereo pass before instantiating the coordinator. It compares all 3,072 frames after each operation with that baseline. Both WASM modules have zero imports and separate memory. This checks interleaved deterministic renders, not simultaneous scheduling, uninterrupted physical output or latency.

## Limits

One fake peer and one local client. The room occupies 372 bytes in the fixture, excluding caller-owned hub, link, trace and arena. Four packet slots and four hub requests. No heap or PB entry in the coordinator. Up to eight actions per registry. evidence.txt records code hashes and compiler stack reports. M0+ and M33 objects use 492 and 474 bytes of text and zero static data/BSS. Step stack estimates are 128 and 120 bytes excluding callees. No linked target, transitive stack, SRAM closure, WCET, authentication or real network qualification. Replay the same operations for future desktop, browser and firmware integrations.
