# D05 · HAL windows and asynchronous ranges

[Header](contract.hpp) · [Examples](examples.cpp) · [Support](support.hpp) · [Player](player.html) · [Build guide](CHECKS.md) · [Decisions](DECISIONS.md)

Press **Play** and listen for the upper voice on beats three and four. Switch **Sample read** to a short read or device removal. The bass continues in every mode. Only a complete page lets the second voice join.

Use the prepared buffer for the protocol. Pass one descriptor to move a whole range. Let the adapter drive hardware. No driver base class, automatic scheduler slot or per-cell progress call.

## Build and bind

Include `contract.hpp` in C++17 with D01 and D04R at the [pinned sibling paths](CHECKS.md). Include D02 explicitly for communication or detachable endpoint pairs. Use `minimidi::hal` and `minimidi::calls::Status`. No processing, application or SDK dependency.

Bind one duplex D02 Endpoint per detachable function. Its rx and tx share one attach generation and detach together. This applies to paired controls as well as MIDI and byte streams. Prepare capacities and permissions separately for each direction. Use separate audio tracks for capture and playback. Record stable identity and session, adapter and format, rate, channel map, capacities, generation, owner, accessible memory, alignment, lead and deadlines. Assign core, bus, pins, IRQ, DMA and PIO resources and check conflicts before admission. A composite device can provide several functions. A browser or OS adapter consumes the same logical representation.

Serialize all owner calls, including reads. A device, worker or IRQ receives a reserved range and a copied ticket through a separate synchronized handoff. Never concurrently mutate the C++ owner object. Publish after writes and before consumption with appropriate synchronization in both directions. The adapter owns cache maintenance, barriers, interrupt acknowledgement and any physical staging. A local pointer or ticket cannot cross a wire.

**Construct before use.** Construct display and storage lanes in stopped setup and retain them at stable addresses. For static lanes and endpoints verify that the loader runs C++ initializers before any access. Clearing BSS alone cannot bind a buffer. Account for alignment, startup code, initializer tables, stack and any linked helpers such as memset. Pay this cost at setup. Do not initialize lazily inside PB.

## Five families

| Family | Bind | Exchange |
|---|---|---|
| Communication Streams | D02 Endpoint with MidiWindow or ByteStream | Engine reads rx and writes tx. Attach once, resolve the session per turn |
| Audio I/O | D01 Track of Pcm per planar channel | Receive for exclusive input, borrow for immutable output, complete after retirement |
| Control I/O | Controls of prepared capacity N per direction | Append in frame order, read by index below size, clear after the last reader |
| Pixel Output | Pixels with width, height, format and optional stride | Render an image or tile with put, freeze bytes and submit via Output |
| Storage I/O | Input, Output or typed Lane | Submit a bounded object range, dispatch once and collect later |

**Streams.** Publish each short MIDI direction once per 32-frame interval even when empty. Preserve identity and order. Basic arrivals use offset zero. Retain D02 offsets for scheduled events. Budget 51 events per window including releases. The independent 64-byte queues persist between turns. Respect whole-write refusal. USB packets, SysEx framing and transport pacing stay in the adapter. APC lights and MIDI pedals stay MIDI. End views and reconcile held notes before detach.

**Audio.** Each window holds 32 signed PCM16 samples. Prepare disjoint capture and playback tracks for overlap. D01 allows one outstanding transfer per track. Agree absolute block, epoch, local rate and output lead before use. Verify readiness for all channels together at the boundary. A readable slot alone cannot establish that the producer met its deadline. On a miss report the gap and choose separate silence or suppress consumption. Never replay stale audio or advance into a live reservation. Failed receive completion clears the slot. Account for packet adaptation, drift and physical cadence outside PB.

**Controls.** One ordered batch per direction per interval. Kind::axis uses x from 0 to 65535. Touch, move and lift use both coordinates in that range and stable contact IDs. Delta uses signed counts in x. Button and gate use 0 or 1. Microvolts uses calibrated signed x. Unused y is zero. IDs are local 16-bit values. Offsets 0–31 preserve ties. Check original widths, supported kinds and IDs before narrowing. Invalid values or backward offsets return invalid, full returns busy, both unchanged. Reserve release space before accepting downs. Preserve held state across clear. Stop admission on loss, reconcile contacts and release gates using reserved capacity before session reuse. Calibration, debounce and physical limits belong to adapters.

**Pixels.** Use Format::mono (MSB first, nonblack on), rgb565 (little endian) or rgb (R,G,B bytes). Stride includes padding. Coordinates outside the tile return false. Bind destination origin and wire packing separately. Freeze the whole submitted array including initialized padding until terminal collection. Render into a disjoint buffer during refresh. Mono pages, GRB strips and serpentine matrices can be mapped on output. A 240 × 240 RGB565 image takes 115200 bytes, an eight-row tile 3840. No forced whole-frame copy.

## One transfer

1. Construct Input with a writable byte array and object extent in bytes. Output takes a read-only source. Lane of int16_t or const int16_t accepts native PCM16 arrays. Pin one array and one object generation per lane. The local range starts at element zero. End all readers before resubmitting. For overlapping transfers bind independent nonaliasing lanes.
2. Call submit(offset, bytes, ticket). Check accepted before using the ticket. Offset is object-relative. Reject zero length, fractional elements, capacity overflow and intervals outside the object. A valid second offer returns busy even with an unread completion. D04R serial exhaustion returns exhausted. Refusals preserve the ticket and old publication. Acceptance revokes prior views.
3. Reserve downstream space before start(request, echo). Idle leaves outputs untouched. On ok dispatch the pointer, byte count and offset as one operation. Keep owner and echo tickets distinct. HAL can chain physical segments internally. For mapped memory use direct qualified views where appropriate.
4. Only after confirmed quiescence and memory visibility call finish(echo, actualBytes) or fail(echo). A mismatched count posts failure with no usable prefix. The ok return acknowledges posting. Duplicate or wrong tickets return stale. On launch refusal fail the active item without starting device access.
5. Call poll(ticket, scratch) on a later owner turn. Only ok exposes a read-only pointer and exact byte count. Pending, stale and failed clear scratch. Success and failure consume the ticket. Keep storage pinned through all downstream readers. A write acknowledgement does not imply durable flush. D01 reservations still require independent complete.
6. On removal stop admission. Start queued items without launch and fail them. Abort active work externally and confirm retirement before failure. Drain results, late callbacks and all retained references before replacing a spent session. Timeout alone grants no reuse. Quarantine partial writes and preserve the prior active generation. Never spin in PB.

The [probe](acceptance.md) uses one 2048-byte request, independent audio and MIDI turns and a short display transfer followed by retry. It tests portable transitions only. Consumer libraries own musical examples and scene policy.

## Follow the consumer

[examples.cpp](examples.cpp) uses [support.hpp](support.hpp) to capture both edges of a gate pulse at frame 9 and draw them on separate rows. The display borrows the padded tile. A separate 32-frame job halves the captured sample from 1200 to 600 and forwards MIDI. The storage probe exercises saturation, short completion, retry, stale notification and removal.

[listen.cpp](listen.cpp) submits one 2048-byte read and renders the first two beats using only bass. A simulated adapter retires once. Full collection exposes all 1024 PCM16 samples. A 2046-byte result or confirmed removal publishes no samples. The display distinguishes the simulated causes even though both yield failed collection. The 48 kHz Web Audio loop uses the actual C++ output rendered through WASM. The position follows the audio clock. Changing the outcome restarts the phrase. Mute preserves playback time and Stop resets it.
