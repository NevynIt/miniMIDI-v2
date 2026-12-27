# R258 · FW-I06 · Session views

[Open the hosted workbench](https://ai.dweomyr.it/minimidi/virtual-rig/r258/) or open build/index.html offline. Reset and stage a race, then step twice. Both views show the remote mute. The later local level edit is stale. Disconnect, request a level locally and step. Reconnect to see both revisions match. No audio or device access.

## Import

Can two independently navigated surfaces observe one applied mix across reconnect? Import surface.c and surface.h into a serialized RR owner with R240 f6f72303 action.c and R209 d1f718a1 comm.c. Use the include and source lists in check.sh, excluding demo.c from production. R204 1ce55d19, R207 86442b88 and R215 c8a64a4b are transitive dependencies. pins binds all five staged manifests. The example adapts R240 reducers and the two-seat workflow from R182. No room server or player required.

Initialize one hub with a fresh nonzero epoch per session, zero two views and one dedicated remote link. Attach seat 0 with NULL link and seat 1 with the link. Retain the same seat and link for each view. Quiesce endpoints before attach or detach. Page is private presentation state. Local edits use action_submit. Remote edits use surface_encode and mc_put_bytes on RX. Use increasing nonzero sequences per ticket and the observed revision. One surface_poll consumes at most one packet. Global FIFO order starts at successful hub submission, so a delayed packet can be overtaken before admission. Return status to caller, discard rejected frames and never auto-retry. Run one action_step then surface_refresh for each attached view. Route the result by peer and sequence. A detached view keeps its cached state. Attach replaces the ticket, resets both byte queues and snapshots current state. Never reuse an epoch across hub restarts.

V1 little-endian uint32 intent words are version, epoch, ticket, sequence, expected revision, action ID, value. Seat identity comes from the endpoint. Snapshot words are version, epoch, ticket, revision, count and registry-order values. TX is an exclusive synchronous loopback with one write and one validated read per remote refresh. The trusted stub omits network framing, authentication and asynchronous delivery. Any refresh failure requires resynchronization.

## Replay

Run bash check.sh and node browser.cjs from this directory. Use FIRMWARE to relocate the sibling R directories. Requires GCC with ASan/UBSan, emsdk clang at the path in check.sh, arm-none-eabi GCC, Python, Node and Playwright Chromium. Hosted browser check expects the existing Virtual Rig service on port 8106 with build/index.html installed as build/r258/index.html in its deployment tree and the accompanying r11 route changes.

41 native and WASM rows match golden.csv. Inputs are opcode and value. Opcodes 0–9 are local edit, remote send, poll, step, reconnect, local navigation, remote navigation, resend, malformed send and detach. Columns after input are L03 status, then page/ticket/revision/level/mute for each seat, last retired seat and sequence, RX depth, view bytes and online flag. Only read retirement fields on a non-idle successful dequeue. parity.cjs checks outcomes and matching attached snapshots. Tests cover clamping, stale edits, duplicates, malformed input, fifth packet busy, one-frame drain, pending and buffered edits across ticket changes, offline local progress and reconnect at revision 5.

## Limits

Two views of 56 bytes each in the fixture. Four 64-byte frame slots per direction, four hub requests, up to eight registry items, 28-byte request and at most 52-byte snapshot. No adapter heap, PB callback or audio clock. Reducers must be bounded and non-reentrant. evidence.txt records object hashes, sizes and static per-function stack estimates. Cortex-M0+ and M33 adapter text is 724 and 720 bytes with zero data/BSS. Largest adapter function stack estimates are 160 and 176 bytes respectively, excluding callees. No linked target, transitive SRAM, cycle or WCET qualification. Browser and native host are functional checks only. Desktop, mobile and board consumers should replay these rows before adopting the adapter.
