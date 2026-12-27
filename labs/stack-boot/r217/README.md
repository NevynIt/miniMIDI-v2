# R217 · FW-E04 · Stack Boot

Can a serialized owner keep identical devices distinct across empty slots and replacement? Functional pass. [Try the live C trace](https://ai.dweomyr.it/minimidi/stack-boot/r217.html). Board 1 disappears with its child, board 3 stays at ID 11 across spacer 2. Child ID 2 returns with generation 6 replacing 2. The real R209 byte queue refuses generation 2 and a late removal cannot evict the replacement.

## Import for FW-E05

Copy registry.h and registry.c, compile C11 with R204/include and R209/include. No link dependency for the registry alone. Initialize one mr_tree to zero per owner lifetime. Call mr_add with slot 1..8, port 0 and zero parent for boards. Assign a unique nonzero 32-bit board UID token (fixture identity, do not truncate physical UIDs). Ports 1..4 require the live parent mc_session and nonzero VID. Physical discovery supplies the path and capabilities. ID = 1 + 5*(slot-1) + port. Compare both fields of the session. Verify identity before restoring saved intent on a reused path.

Consume out.event[0..count) before the next change. attached=1 adds one node. mr_remove emits descending child ports then board, or just the named leaf. Refusal emits nothing. Treat mr_get pointers as borrowed until the next mutation. mr_match returns all live paths with all required bits, bit ID minus one, including across holes. Zero mask enumerates all. For each transport quiesce consumers and producers before mc_reset at detach and replacement as in demo.c. Never recycle generations. Exhaustion refuses new attaches, restart only after retiring all old references. No concurrency or persistent session IDs across boot.

## Replay

From this directory run bash check.sh with the staged siblings in /mnt/data/Firmware (override BASE). Requires GCC, Bash, Node, Arm GNU and /opt/emsdk/upstream/bin/clang. Browser check uses Playwright with node browser.cjs http://127.0.0.1:8102/ against the existing hosted server. build.sh regenerates build/tree.wasm. Serve the reviewed copy tree217.wasm. Exact comparison with golden.csv covers both PC and WASM. CSV fields are action, result enum, count, attach flag, MIDI and compute masks (low 32 bits for these two demo slots), action echo and five ID/generation pairs. Actions 0–3 attach board, attach USB, remove board, remove USB on slot 1. Add four for slot 3. Actions 8 and 9 replay old traffic and removal. Synthetic input only. check.c covers all 40 paths with sanitizers.

## Scope and pins

Architecture 3a51b72, plan 603a5a2. R204 1ce55d19b1374744b0a157f0f4a245b5cda60c47 fw.h v1 and R209 d1f718a124df9ffffc58fb7a2256e99c3d111e20 mm_comm.h v1 and comm.c verified against producer commits. Reuses R163 4a34d03c4681 path/epoch distinction, R158 e3cd03835a3d capability refusal and R123 generation fencing. No player or hardware changes.

Bounded synchronous owner calls only. Lookup and port attach constant work, board attach checks at most eight UID tokens, detach visits at most five records, match scans 40. No allocation, waiting or callbacks. Caller supplies 804-byte tree and 108-byte batch. Evidence records compiler object sizes and individual static stack frames, excluding caller and transport. No PB, linked placement, scheduler, physical bus, timings or WCET qualification. REVISION and SHA256SUMS in stage identify source and contents.
