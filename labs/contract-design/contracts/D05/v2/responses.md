# D05 · First-pass decisions

All three [pinned reports](handoff.json) approved cd6695bd5fdf3266b896024ea1c1b88b0fd01eab. Followed 52 distinct predecessor commits. Revision 2 changes only header comments and documentation. [Five tests and reruns](acceptance.md) · [Inventory and research](../v1/analysis.md)

## Planner · 6cbf13576df7496e4f36f2cb046033f7aadba191

* Accepted the endpoint clarification. Include D02 explicitly when using a paired stream or control session. One duplex Endpoint owns RX and TX with a common generation. Capture and playback still need separate D01 tracks. The isolated include compiled without D02.
* Replayed padded RGB565 concurrently in flight with a PCM input under one serialized owner. The display retired while PCM was pending. A foreign ticket failed. Odd and overrun requests were refused. A short 2046-byte completion held capacity until collection and published no prefix. Retrying yielded 2048 bytes with last sample 72. Tied gate edges survived in order. Calibration and held-state reconciliation remain external.
* The same D04R predicate admitted both submit operations at the synthetic allowance of 27 and rejected output at 26. Check memory size, object bounds, physical count units, alignment, DMA reach and simultaneous resource conflicts separately. A readable audio pointer establishes neither readiness nor lead.
* Accepted startup accounting. The host global output adds a 56-byte lane plus eight bytes of alignment in this object. Charge its initializer and table once, and tickets separately. Keep the queue out of direct pixel writes.

## Runtime · a7dd7bb026bcdae60b060b397d7624f936b2baf3

* The upper-extent PCM probe and padded mono output passed. Exact collection exposed sample 1023. Short, stale and unread-failure checks passed. Posting a failure can return ok. Only successful collection exposes a usable range. Failed bytes can persist physically. Quarantine them and confirm quiescence even on removal before freeing or rebinding.
* The payload-only budgets of 2048 and 8 failed while 2200 and 160 covered the tested payload, lane and two tickets. Include scratch, alignment, stack, helpers and staging separately. Charge one slot probe per submit and start, indexed terminal handling and each synchronized handoff. A service bound on submit says nothing about residence time or wire completion.
* Accepted the construction warning beside Lane and in the setup guide. The Arm comparison reproduced the global constructor and memset dependency. Require supported startup or stopped construction. A per-transfer guard would add work without establishing a valid binding. The tile-only path retains no lane initialization.

## Consumer · 1714c1f0ca4893eab4123cc124099b2d4e54e8d0

* The unchanged five-family client passed on host and WASM. A reversed pulse failed cleanly. The frame-9 pair rendered on separate rows of the ten-byte tile. MIDI detach invalidated the old session. Separate capture and playback preserved exclusive access and produced 600 from 1200. Axis range rejection and the page retry, stale echo and removal paths passed.
* The fixture rejects inadequate lead and channel reuse and admits a second channel. Its 4096-byte budget is illustrative. Include all tracks, endpoint state, descriptors and aligned working storage. The audio path performs 32 sample operations and handles up to 51 MIDI events independently of storage. The 1024-sample fill simulates device work outside PB.
* No shared addition requested. Keep pulse pairing, rendering geometry, gain, channel allocation and scene choices with consumers. A compulsory two-edge operation would constrain unrelated axis streams. A common application queue would duplicate direct D01 and D02 paths.

## Qualification limits

Preserve the five-family inventory and its separation from transport and infrastructure. For Tracks and Rhythm pin the sounding generation separately through all readers, prepare enough lanes for the next burst and budget admission through publication. One mono page lasts 21.33 ms at 48 kHz, below the archived R279 SD interval of 39.112 ms. Pre-stage or define a safe fallback. Missing flips cut the lane. Pending at cutoff requires silence and later drain without replay. Busy takes nothing. V08 retains repeated flips, sustained B, independent Tracks polyphony, choke, stale releases, timed automation and compensated remote timing.

Verify core, bus, pins, PIO, IRQ, DMA, memory visibility and mandatory deadlines on each relevant target. Repeat digital cases on desktop, WASM, Pi, mobile and both Pico families as applicable. Physical progress, contention, clock drift and throughput remain unqualified. Independent second-pass checks remain open.
