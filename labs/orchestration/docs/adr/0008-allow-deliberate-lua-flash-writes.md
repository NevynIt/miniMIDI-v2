# Allow deliberate flash writes from Lua

Jill wants the installed firmware to travel between rigs without silently saving the last session. Normal song and performance saves go to SD. An explicit Lua write or a deliberate web action can change flash. This supersedes the earlier requirement to use the web interface for every flash change.

## Consequences

Keep the built-in set playable with no card. If saving fails, retain edits in memory and report the failure. The stock firmware never autosaves to flash. Opening a song leaves the transport stopped.

Writing data and changing the image a worker boots are separate operations. A Lua script can request a worker update. Show the selected target and candidate build and accept explicit activation at the local terminal. Keep image checks, interrupted-update recovery and rollback independent of the console.

Check the writer with a deliberate data write and readback. Separately compare the user storage area before and after ordinary boot, editing, song loading, Stop, a failed SD save and restart. Distinguish user data from the updater’s own recovery records.
