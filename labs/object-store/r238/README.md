# Object Store · R238 · FW-HAL-STORAGE v1

Can a 32-frame job tell requested storage from published bytes without waiting for a file worker? **Functional pass** in the offline contract. Real-time admission remains unqualified.

[Storage in flight](https://ai.dweomyr.it/minimidi/object-store/?storage) · [Native and WASM evidence](evidence.txt) · [Golden rows](golden.csv) · [Browser check](browser.txt)

Drag to the last copy, then advance one turn. For output, advance to the final turn for the separate flush. Removal and failure discard 512 staged bytes. This runs the actual provider in WebAssembly with simulated memory, no device access. Standalone index.html works offline. Verified at the assigned Labs origin on port 8105 with muted Chromium. Authentication at the public edge was outside scope.

## Integrate

Import storage238.c and storage238.h at the staged REVISION on labs/object-store under labs/object-store/r238. Compile C11 and link from C or C++17. Include file238.h only for the optional desktop stdio worker. Build with these verified MIT dependencies from the sibling Firmware handoffs.

| Provider | Revision | Import |
|---|---|---|
| R215 async v1 | c8a64a4b3b1fbe6b90357ff602d23dd0dd3e546c | async215.c and async215.h |
| R207 memory v1 | 86442b88bbe4343264970956275af80274d29577 | memory.c and memory.h |
| R204 FW-T05 v1 | 1ce55d19b1374744b0a157f0f4a245b5cda60c47 | include/fw.h, fixture and runner only for tests |

Source plan 603a5a2, architecture 3a51b72 storage chapter and HAL family 5. R103 inspired late-transfer quarantine, R138 attachment epochs and exact reads, R140 supplied delay inputs, R161 supplied the original MIT Wood.wav and R187 the separate candidate rule. No complete player or physical driver dependency.

### Application contract

- Setup once with st_init and a live R207 arena with four available 64-byte aligned cells. Keep the store, media and queue addresses stable. st_mount assigns a new nonzero session to one fixed-size backend. SRAM and PSRAM use distinct caller-provided arrays with the same byte semantics. Flash models readable XIP only. Never program or erase it. For ST_FILE pass NULL base, a declared extent and one independently opened binary file to the worker. Use one store per backend.
- One serialized scheduling owner calls all APIs except st_worker. PB, callable and RR on that owner cannot overlap. Alternate adapters need an explicit handoff. One separate worker calls st_worker, using the release/acquire mailbox. Only it can touch the file during operation. See [example.cpp](example.cpp). Worker and harness retry loops stay outside scheduled entries.
- st_submit takes byte offsets and a 1–2048 byte loan. READ or STREAM_IN fills the destination. WRITE or STREAM_OUT borrows already prepared bytes. COPY moves a mapped source range into a separate span, e.g. flash to SRAM. The exact half-open range is relative to the backend. The returned data pointer is the start of the caller's span. Direct mapped reads remain possible outside this transfer path with independent ownership. Keep span and backing storage disjoint. No concurrent access to lent bytes from acceptance until ready borrow or retirement. A write borrow is also exclusive. Never alias queue or control data.
- st_next advances a session-bound request cursor only on acceptance. Use separate cursors for each stream. Track completion separately. On failure discard dependent spans and reposition explicitly. Queue depth four. BUSY on full head or overlapping outstanding loan. ERROR on bad bounds, zero length, wrong session, write protection or unsupported request. Retry BUSY on another turn.
- st_step performs at most one take, defer, 64-byte copy, file post, pending check or completion. delay is sampled in turns at take. fail_next injects an error before a transfer action. st_poll never services storage. Consume only AQ_READY and end borrows before cancellation, removal or retirement. No partial ready range. st_cancel does not undo side effects. Keep polling and servicing until terminal, then st_retire once. R215 rejects stale tokens.
- Queue st_flush after the final write. It acknowledges previous FIFO writes with a zero-length ready range. Check all write outcomes too. Failed or cancelled in-flight writes poison subsequent flushes until remount. A submitted write can leave a prefix, and a posted operation can finish after cancellation or removal. Keep an unpublished candidate separate. Memory flush is an ordering barrier. File flush uses fflush, with no power-loss guarantee. Close, reread and durable installation belong outside performance.
- st_remove immediately hides completed ranges and rejects new work. Posted file buffers stay quarantined until the old worker acknowledges. Keep the old file context live through that acknowledgement. A hung worker leaves a pending request indefinitely. Drain and retire all tokens before remount. Replace a failed file session explicitly. A short transfer fails that request and publishes no bytes. The injected EOF test retries an independent valid range. Physical disconnect detection belongs to the backend owner.

## Reproduce

From the staged directory run `bash check.sh`, `python3 embed.py` and `node browser.cjs`. Set FIRMWARE to relocate the verified sibling handoffs. Uses GCC/G++, Emscripten clang, Node/Playwright Chromium and Arm GCC. The script checks prerequisite manifests and fixture hashes, compares native and WASM rows and requires the same WASM build bytes. The seed option is for deliberate reference regeneration only. Regular web/build.py embeds the demo. refresh.py accepts the previously built R215 home HTML to install only this route in the checkout.

- [trace.c](trace.c) checks 25 scenarios and 1,110 matching rows. One step then one poll per token per 32 frames at 48 kHz. Range [509,2557), byte i = (13 + 17i) modulo 256. Modes 0–4 are input, output with barrier, removal, fault and flash copy. Actions follow st_action, statuses follow aq_status, −1 means absent. The flush uses zero added delay. Staging counters remain diagnostic only.
- R140 results/usb.csv at 5835a51ef6988cbf75ab9bfa5931c249b7246da9 lines 282, 13 and 1919 measured 5986, 7980 and 10795 microseconds. Ceil to 9, 12 and 17 turns. Inject these gaps plus zero and 60 turns before copying. The model adds the copy cost separately. This establishes no physical rate.
- [check.c](check.c) runs ASan/UBSan, checks exact reads, unequal adjacent chunks, untouched neighbours, saturation, overlap, end bounds, sticky drain failure, removal, cancellation, short reads and retry. A withheld worker left all 400 T05 PB calls BUSY with empty ranges. The C++ worker checked 2,000 spans against the fixture.

## Resource envelope

PB fixture polls one token, no events, voices or ports. RR executes one step. Submission checks at most four loans and one R215 slot. A service turn moves at most 64 bytes or posts one operation. Only the unscheduled file worker invokes the potentially unbounded file callback, once per post. No allocation inside provider operations. Desktop stdio may allocate.

Arm GCC 12.2.1 Thumb -Os freestanding storage238.o text is 1176 B M0+ and 1116 B M33, zero data/BSS. Each needs 268 B store including queue, 256 B arena, 12 B per stream, 8 B per token, 16 B per returned range and up to four external 2048 B loans. Host store 344 B. R215 and R207 separately linked. Compiler stack frames and object hashes in evidence.txt. Summed PB st_poll + aq_poll frames are 48/40 B, excluding caller. st_step frames 40/24 B before callees. Place scheduler code, linked R215 callees, constants, stack, state and PB spans in internal SRAM. Keep external accesses on service turns. No linked placement audit, emulator count, target clock, measured cycle maximum or justified WCET. External latency, IRQ, bus and DMA interference require separate target qualification.

R269 owns watermarks, wrap, deadlines and underflow. R238 supplies transfers only. FW-L06 consumers must distinguish preparation from activation, Q07 must separately measure physical service and G01 must budget scheduler calls. Shared checks 4–6 cover preparation, recovery and exchange across nine profiles. No shared behaviour change.
