# Advertise each lane’s channel map on channel 0

Every active TDM lane has a known system channel at position 0. Its writer advertises the purpose of the other 15 positions there. A listener can identify audio, MIDI and other data even when the channel assignments vary between stacks. A board can send a command directly to a peer, which replies on its own lane.

## Who decides what travels

The bus manager coordinates the map during discovery and setup. A has this role in the [three-board example](../../INTERVIEW.md#example-channel-map-for-r02). The role belongs to whichever board manages the stack.

1. [Stack Boot](../../../stack-boot/BRIEF.md) discovers the boards, assigns resources and verifies the assignments before transmitters start. It establishes a common configuration epoch and start time.
2. Audio Buffers uses that start to [count frames](0006-count-tdm-frames.md#what-the-count-means). Frame sync marks each audio frame. The common start tells listeners which frame begins each group of 32.
3. Each active writer describes its assigned channels on channel 0. Every active board listens to channel 0 on all active lanes, regardless of musical connections. Advertising a map conveys the current assignment. Only the bus manager can grant a lane to a writer.
4. The Patchbay connects the resulting sources and sinks. For example, both A and C can use B’s dry synth output. A cable change leaves the physical channel assignment intact.

## What goes in a block

Each message channel carries a self-contained 64-byte block per time slot, including an idle block when there is nothing to send. Include the block type, useful length, sequence information and checksum. A larger transfer uses successive blocks with explicit fragment boundaries. Keep bulk transfers off the system channel. PCM channels continue to carry one 16-bit sample per audio frame.

Channel 0 contributes one 16-bit word in each of the 32 frames. The first word has the same layout in every system block.

| Bytes in channel 0 | Purpose |
|---|---|
| 0 | Eight system flags. Assign one to the writer’s Panic request. Reserve the other seven. |
| 1 | Block type, such as idle, command or reply, channel advertisement, diagnostics, synchronization or device status. |
| 2–63 | The remaining header fields, data and checksum. |

Read the known flags of a valid system block even when the receiver cannot interpret its type. Skip an unfamiliar payload. This keeps Panic available while the ordinary queue is full or the writer has nothing to send. A receiver that validates the whole block before acting waits for the checksum. The response time needs measuring.

## One block describes the lane

List channels 1 through 15 in position order. Each entry carries one byte for signal type and one byte for the writer’s local port number. Mark unused positions explicitly. Names can be obtained separately. This takes 30 bytes. Along with the two fixed bytes it leaves 32 bytes for identification, other header fields, checksum and spare capacity.

Advertise the map at activation, on change and every 100 ms while active. At 1,500 time slots per second the periodic advertisement takes one of every 150 system blocks. The writer still reports its flags in the advertisement.

## Panic requests and rig state

Any board can request Panic. It responds locally and repeats its request in its own system flags. Every board enters [Panic until explicit Resume](../../../orchestration/docs/adr/0002-stop-at-handoff.md#panic-stays-engaged-until-resume). A board that receives a request keeps its own request bit unchanged. If two boards independently request Panic, both show their requests.

| What happened | A requests | B requests | C requests | Musical output after delivery |
|---|---|---|---|---|
| Normal playing | No | No | No | Playing |
| C requests Panic | No | No | Yes | All silent |
| B also requests Panic | No | Yes | Yes | All silent |

This prevents boards from sustaining a request by echoing one another. A missing block, a disappearing flag or a reconnect cannot resume playback. [One explicit Resume](0010-resume-the-rig.md) from any board clears all earlier requests. A simultaneous Panic wins.
