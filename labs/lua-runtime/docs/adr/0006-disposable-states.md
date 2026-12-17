# Give every active workspace a disposable Lua state

A shared interpreter with per-console environments used 20,471 bytes after three assignments on the host. A player removing `mm.synth.note` also removed it from the other two environments. Separate interpreters used 51,777 bytes in the same test and isolated that edit. They also allow independent memory limits, garbage collection and teardown. Keep the higher cost optional. Allocate a state and its job record only when asked and return both on close.

Run one job per turn on the control core. A Lua coroutine owns resumable execution for that job. Its suspension leaves no C call stack to keep per shell. The Arm probe leases one temporary stack for all active Lua calls and releases it after the last state closes. [Measurements](../results.md) cover the trade between dispatch overhead and the length of an uninterrupted turn.
