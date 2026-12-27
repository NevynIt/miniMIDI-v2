# R261 · FW-I11 · Lua lets go

[Run the silent trace](https://ai.dweomyr.it/minimidi/lua-runtime/r261.html) · [API](console261.h) · [Replay](golden.csv) · [Measurements](evidence.txt)

**Offline only.** Can a short console transaction control a prepared player and then disappear? Yes in the software fixture. Can the interpreter promise a strict synchronous deadline? No. A Lua instruction count cannot bound parsing, string work, allocator latency, emergency GC, stack or shutdown. Do not schedule the VM as a performance RR, PB or synchronous callback. The performance flag rejects entry even with work queued. It freezes an existing VM until offline service resumes. To free memory before Play, detach offline first.

## Import

Use the producing commit in /mnt/data/Firmware/R261/REVISION, labs/lua-runtime/r261. Import console261.c and console261.h with Lua 5.4.8 core and lauxlib. [check.sh](check.sh) lists all sources and compiler flags. Link the same R209 comm.c, R240 action.c, R215 async215.c and R207 memory.c with R204/include. The staged Lua archive matches the lab vendor archive and [Lua license](LUA-LICENSE.txt). The MIT provider code follows the lab runtime's count hook, R43 link ownership, R118 applied feedback and R07/R129 independent transport. [pins](pins) fixes the staged manifests including R209 d1f718a124df, R215 c8a64a4b3b1f and R240 f6f723031284. The demo supplies synthetic transport input, a deterministic Send X reducer and a prepared note consumer. No real device, controller, audio engine or storage dependency.

1. Serialize calls on one offline owner. Initialize R209 with a unique live id and generation, and R240 with a fresh epoch and a dedicated connected peer. Register action 1 first. Its bounded pure reducer accepts a 0–127 request and returns a small unsigned value. The fixture clamps at 100. Zero initialize one i11_console and call i11_attach with those borrowed owners. There is no VM at attach.
2. Use mc_feed with an independent mc_lines per stream or put one complete text chunk per RX frame. Maximum 64 bytes including LF. Use the R209 consumed count on retry. One i11_step(c,false) handles at most one RX load, one resume, a wait or one TX attempt. Four frames per direction. No base libraries, file loader or bytecode input. Each command has a fresh environment. Only the last integer result is printed. The deliberately unavailable slow() binding returns DENIED before any slow work.
3. For example, return send(123) yields after one R240 submission. A full four-slot R215 queue returns BUSY and closes the command. The user can retry explicitly. Outside the interpreter call action_step once per owner turn and route each terminal result through i11_feedback. The full request must match. Only applied or unchanged replies return actual state to Lua. The peer race reports STALE. A missing reply waits without polling Lua. Retire on disconnect. An already applied action survives VM errors and cancellation. No automatic resend.
4. Drain MC_TX. A blocked reply is held without re-execution. On detach call i11_detach before resetting the link and its line assembler. Drain expired actions through the owner. Drop the adapter storage after detach. A session change also invalidates the old ticket at the next offline step.
5. Omit the adapter and interpreter entirely for fixed playback. The music owner must retain only copied values and prepared events. No VM pointers, timers or Lua hooks belong to it.

## Acceptance

Run `bash check.sh` here with the five pinned provider directories under /mnt/data/Firmware or FIRMWARE. Needs GCC, ARM GCC, Emscripten, Node and Python. The script runs the host tests, matches both native and WASM to golden.csv, replays under ASan/UBSan and builds optional ARM archives. In the lab checkout refresh the existing menu via `python3 ../tools/web.py` from r261 and run `/opt/browser-venv/bin/python browser.py`. [Browser checks](browser.txt) exercise both widths and stub only the authenticated return destination.

| Case | Expected outcome |
|---|---|
| 0 | Queue 123, wait, apply 100, resume and return OK 100 |
| 1 | Infinite loop yields seven times and exits on resume eight |
| 2 | Exponential string growth returns MEMORY within 32 KiB requested live heap |
| 3 | Slow native operation refused |
| 4 | Four occupied slots, BUSY, owner drain, explicit retry succeeds |
| 5, 7 | Performance lock before load and after load respectively, offline resume succeeds |
| 6 | Disconnect during wait, stale work retires without changing Send |
| 8 | TX full, drain, one OK 42 reply |
| 9 | Peer applies 88, earlier revision rejected |

Native checks additionally recover in the same session after a runaway and syntax error and invalidate pending work on generation change. Trace rows give case, frame, stage (header enum, 20 matched feedback, 21 unrelated or retired, 22 unplug, 23 detached, 24 and 25 pass checkpoints), resume count, live VM, pending, applied Send, revision, note event count and held pitch. Each case ends with the reply and unsigned note hash 2937560146.

[notes.inc](notes.inc) copies the first 64 Afterglow on/off rows (absolute frame, key, velocity) from R07 expected.csv at be022f0b0d8e. The 48 kHz consumer checks at most one event per 32-frame window. D3 (MIDI 50) stays held through unload. The first checkpoint is the last whole block before frame 845505. The second completes 32 attacks and 32 releases with the same hash across all cases. This demonstrates event continuity with one monophonic projection. No PCM or wall-clock deadline claim.

## Costs and adoption

The count hook requests a yield every 128 VM instructions. Eight resumes maximum per command, one outstanding request. GC is stopped between load and close except Lua emergency recovery. The allocator charges requested live bytes, excluding allocator overhead, temporary realloc overlap and stack. Native peak 30,307 bytes, zero charged after every close. Host adapter 184 bytes plus borrowed transport and action storage. No background worker. The optional libraries can be removed at link time.

ARM -Os relocatable code with Lua and adapter uses 62,837 bytes on M0+ and 61,889 on M33, zero own static data/BSS. Compiler estimates for i11_step alone are 112 and 96 stack bytes. The archives still require provider, libc, math and ABI helpers. No inclusive stack, execution maximum, WCET or SRAM closure qualification. Crossing R183 lists only 34,892 bytes heap ceiling on PiZero before other usage. Keep Lua absent there by default. Per R185, shared traces do not qualify a device. Native and WASM are the affected experimental consumers. Replay these cases and size the whole image before adoption on RP2040, RP2350 or other surfaces. No shipping behavior change.
