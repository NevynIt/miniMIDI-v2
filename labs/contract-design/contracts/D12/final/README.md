# D12 · Distributed blocks and stopped deployment

Give every processor its own buffers. Transfer complete values with an agreed effective time. A delayed worker must never move another processor's clock. [C++17 header](contract.hpp) · [Executable checks](acceptance.md) · [Research and coverage](DECISIONS.md).

## Set up one direction

1. Prepare one D11 allocation per node. Give each physical lane a single writer for this schedule. Call minimidi::distributed::fits with its available position mask and a nonempty array of Reservation rows. Use a single mask per logical channel on that lane. Validate the combined channel map below before approval. Bits select whole positions repeated each frame. Zero is a valid channel or node. An unused lane needs no rows. Check every simultaneous user, including control, guard and deployment reservations.
2. Obtain a Grant after the controller verifies and starts the endpoint. Give sender and subscribers the same Route containing that grant, channel and lead in blocks. Pin payload size, field definitions, direction, physical mapping, rate and lead in the verified plan. Use a separate route per independently timed stream. One sender can feed multiple receivers.
3. Construct Sender&lt;N&gt; at the producer and Receiver&lt;N,Slots&gt; locally at each subscriber. N is the exact number of payload bytes. Slots is a power of two. Supply the first absolute **effective** block to close, including any priming gaps. Each endpoint has one serialized owner. Never share an object between processors.
4. At production call send(source, value, packet). At reception validate and decode a complete packet before calling receive. At the local cut call take(target, out) once. Use D01 local history at the effective position. Only a successful take publishes a value. A gap requires an explicit fallback. The receiver never waits for a peer.

All names below are in minimidi::distributed unless qualified. Build with D01 only. [Probe and paths](acceptance.md) show actual declarations and calls. No hardware drivers or clocks are included.

### Choose channel IDs across lanes and directions

For every set of inputs that can reach a common decoder, assign **one logical source stream per (Ticket, channel)** across all physical lanes and directions. Start by giving distinct streams distinct channel IDs for each writer ticket. Fan-out of the same stream to multiple subscribers is valid. Those copies must agree on source interval, contents, schema and lead. Give independently timed versions separate channels.

During D11 preparation enumerate the effective routes, including any selectable paths. Bind each source, writer, lane, direction, position mask, schema, lead and destination set to the approved plan. Within each decoder, group by ticket and channel. Reject a group with different logical sources or inconsistent copies before deployment. Check the physical writer against the ticket node. A new interpretation of an existing stream requires a new grant. A listener joining an unchanged stream can use the existing history.

Lane-local channel numbers may repeat only when the adapter verifies and retains lane and direction through demultiplexing. Reject traffic on the wrong physical path before receive. Keep decoder inputs disjoint or translate verified local numbers into distinct logical channels before merging. If the adapter cannot prove that separation, reject the plan. Packet carries neither lane nor direction. Two Route objects with identical fields cannot distinguish such inputs. The per-lane fits check verifies reservations only.

For example, two independent stems from node 2 on lanes A and B cannot both enter the same decoder as channel 0 under one ticket. Assign A channel 0 and B channel 1. This also separates two control banks without any additional wire fields.

## Time and arrival

All participating nodes count shared frame sync from an agreed nonzero epoch. Audio time never rewinds on a seek. A minimidi::Block is the absolute first frame divided by 32. Worker::start alone takes a **frame** number and refuses misalignment. Sender and receiver use block numbers. Absolute frames and epochs are 64-bit. Retire the epoch before the next block would exceed last_block. Never infer epoch or generation from a ring index.

The effective block is source + lead, computed only within the representable range. The source stamp survives transport. Lead is independent of ring depth, ingress service time and the return route. If a producer processes an older input, stamp the actual chosen source interval of its output. Record all hop delays in the plan. Parallel local and remote consumers of the same modulation must apply the same complete version at the same effective frame. Use a local subscription or an equivalent scheduled local cut. Shared clocks alone cannot make late data timely.

The receiver admits targets from cursor() through cursor() + Slots − 1, bounded by last_block. Size for maximum early arrival relative to the next unclosed target. With lead two and arrival before the source block's cut, at least three positions are needed, so choose four. Lead zero needs a proved pre-cut delivery path. Full-block serial transmission generally needs more. Never read a partial in-flight interval.

| Operation | Contract |
|---|---|
| send | On true the independent output packet owns a copy. Source must advance. Jumping abandons intervening blocks. On false no output change. If the HAL stalls, retain that packet locally until the deadline or discard it |
| receive | First valid copy wins. Out-of-order packets within the window are allowed. stale means wrong identity, channel, lead or pre-start source. late means already closed. early needs separate retention or drop. duplicate never overwrites. invalid covers an unusable route or time overflow |
| take | Exact cursor only. ok copies and consumes one value. gap zeroes the output and advances just as ok does. invalid leaves both untouched. Never interpret a cleared bank as an applied update |

Bound all arrival attempts per service period, including malformed packets, duplicates and retries. Reserve ingress work for that maximum and define a drop or isolation policy for excess arrivals. A constant-time rejection alone cannot bound an unlimited burst. Construct endpoints during stopped setup.

The window cannot alias two distinct admitted targets. A ring position is free again only after its cut. There is no per-cell clock or per-sample lookup. If the owner misses a cut, suppress that output. Close skipped positions only within an admitted recovery budget, discarding their data. Otherwise isolate and rejoin with a fresh grant. Never play stale catch-up traffic.

### Local regions and routing

For a fixed 64-byte region use D01 Track with Payload&lt;64&gt; and take into an available local edit view. For other types decode explicitly into a live, aligned local object. Advance the track in timeline order even when no consumer listens. Retain the configured history and switch D08 routes at the block boundary. Keep the stream and gain policy separate. Never reinitialize a track merely because the listener changes. D01 lifetime and clearing rules still apply. If the view is busy, take into owned scratch and suppress the affected use before the cut. Pin prior storage until readers and transfers retire.

Use silence for missing PCM, no newly arrived MIDI, and hold the last whole validated control bank where the policy permits. Preserve ordered D02 offsets 0–31 including equal-offset order. Budget pending releases, retriggers and carry. If note ownership becomes uncertain, silence or release that owner's voices locally and resynchronize before fresh attacks. A stale release must not kill a new voice. Never replay a missed attack. For atomic multi-channel updates pack the complete record in one payload or assemble and validate the entire version before publishing. No global barrier. On clock loss stop relying on the epoch, withdraw affected transmitters, reacquire sync and use a fresh epoch. Panic and explicit resets invalidate affected history per plan.

## Wire and cost boundary

Packet is a local value, never a struct dump. A portable diagnostic encoding can concatenate big-endian unsigned epoch (8 bytes), node, generation, plan, channel and lead (4 each), source block (8), then N prepared bytes. That is 36 + N bytes before integrity and framing. For a PCM schema specify signed PCM16 order explicitly. Reject wrong size, incomplete or corrupt records, unauthorized sources, invalid fields or impossible offsets before receive. No CPU address, padding, C++ object layout or generic pointer crosses the link. Fixed mappings may reconstruct invariant fields from an agreed lease only if stale and ambiguous traffic is excluded. Endpoints trust the adapter. No integrity codec, arbitration or physical wire ABI is frozen.

At 48 kHz one 16-bit position carries 64 bytes per block or 96,000 bytes/s. A full Compute word carries 128 bytes per block split into 64 PCM and 64 message bytes. The sample diagnostic record for 64 PCM bytes would leave 28 message bytes before checks, guards and other users if the complete word is available. The mask check alone cannot prove this packing. Explicitly charge allocation, serialization, wire time, skew, FIFOs, service, D05 transfer retirement, local copies, publication, IRQ and contention in D06 and D11. Reserve each bus once. For a distinct maintenance schedule exclude occupied runtime positions or retire them first. Prove throughput and lead separately, including the slowest allowed service rotation and all pipeline turns. Reject a map that cannot fit. Never silently shorten the payload or borrow a live slot.

## Controller and replacement

Use one Worker per logical node under a serialized controller, including separate records for the three flashless workers. The object models selection and publication. It cannot reset a chip, authenticate an image or revoke a copied grant. A Ticket binds nonzero epoch, per-node generation and nonzero approved plan to a node. Keep generations unique within the epoch, including failed attempts. A lost generation counter requires a new epoch. Never reuse IDs or wrap counters into live traffic.

1. Cold start the flash controller. Verify topology, identities, population, signed-off board profile and per-node D10 images. Keep worker transmitters passive. Obtain the Base schedule. A boot dependency must be accessible before its consumer. Select only independently verified content.
2. Call select(epoch, plan, bytes, ticket) from isolated. This opens a fresh attempt. Use the approved SWD bootstrap for flashless workers. For an already resident receiver a separately admitted TDM transfer can stage a replacement into disjoint storage while the affected output is withdrawn. Count the exact prepared payload once, excluding headers, link padding and zero fill.
3. Call wrote(ticket, offset, bytes) for each confirmed contiguous chunk starting at zero. Never count a request or a timeout as completion. Retry metadata only if the underlying write is known safe. Verify exact content, length, target, grants and address ranges independently. Complete D10 staging, setup and connection and check device readiness before ready(ticket). This call checks the ticket and count only.
4. Agree a future aligned frame. Call start(ticket, frame, grant) only after lease, clock, deadline and local start acknowledgement checks. Live means authorized for that interval onward. Enforce the external start cut and lease end. The controller does not advance audio time. Check live(ticket) when accepting delayed management results. Failed calls leave state and output unchanged. Isolate an abandoned attempt explicitly.
5. On fault or replacement call isolate(ticket), revoke affected routing and transmission rights, and invalidate cached grants on every affected endpoint. Reject arrivals from the revoked generation. Already validated local data strictly before the chosen cut may drain if safe. Discard all pending values at or after the cut. Retire the old sender and receiver before binding replacements. A stored Grant is a snapshot with no revocation backchannel. If withdrawal cannot be established, suppress the lane and prevent reassignment until physically safe.
6. Quiesce affected DMA, IRQs, cores and readers, stop D10 groups in reverse order and keep backing storage pinned throughout. Reuse memory only after retirement. Reselect with fresh generation, verify again, rejoin at an agreed future block and restart from explicit control and note state. Do not mix retired history into a new identity. A failed overwrite leaves that path silent until an explicit verified recovery. Healthy paths may continue only if clocks, wiring, reservations and timing remain independent.

Use D05 Lane for pinned local byte transfers where appropriate. Its ticket is local to the HAL and must never be serialized as the deployment ticket. Keep timeout detection, hardware quiescence, cache visibility and cross-core publication in the adapter. No SWD calls inside playback, arbitrary remote execution, dynamic linking on target, implicit end-to-end acknowledgements or hot overwrite.

## Hear a missed deadline

Open the [player](player.html) and press Play. Listen to the duet, then switch delivery mode. On beat three a late packet arrives after the cut. A stale packet belongs to an earlier generation. Both leave 750 gaps in the remote part while the local bass keeps time. Beat four resumes at its original position. Stop resets the phrase.

Trace the checks in [examples.cpp](examples.cpp), the reusable consumer in [support.hpp](support.hpp) and the render in [listen.cpp](listen.cpp). Follow [CHECKS.md](CHECKS.md) to rebuild. The unchanged acceptance document uses paths from the reviewed revision. Its four composition pins belong to D12 v1 and its crosswalk is reproduced in DECISIONS.md.
