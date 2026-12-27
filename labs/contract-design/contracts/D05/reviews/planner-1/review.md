# D05 · Independent planner review 1

**Changes requested.** Reviewed the four v1 documents at D05-draft
`c99a2367338d7c401af1c5b62eef34b4a1ceac4d` against D01-final
`52edc411c59def4a91b763007897953d77e2560d`, D04-final
`cbd4b3b67ae3bc0db20ff60829594bb924eb77c0` and the draft's
D02 communication pin `1a80c02b69613bf41a805a4de5fdd9778e3bf30b`.
Round references use the draft matrix. Historical providers were not rerun.

## Smaller equivalent first · Advisory

Retain five families, one new aggregate, five fields and zero mandatory
functions. Removing y breaks atomic contact updates. Packing channel,
offset and flags more tightly saves little unless channel range is cut.
Keep the single 12-byte record across physical and virtual providers.
Skip separate scalar, gate and contact layouts. Keep D02 windows and
byte cursors, direct D01 lanes and D04 deferred ranges.

Narrow “bind each direction” to applicable facts. Derive block length
and MIDI capacity from D01/D02. A maintenance barrier needs no periodic
batch clock. Bind a shared session once for directions that detach
together. Keep queue identity implicit where a single pinned lifetime
proves it. The example Store and Screen share a Ticket type, so specify
that each value stays paired with its issuing queue even if all three
words match. No universal endpoint tag, extra call or duplicate queue.

## P1 · Material · One ordered control recovery path

Amend Control's “drain accepted prefix first” and “reserve recovery
capacity” to define a single observable sequence across overflow,
publication and detach. Specify the effective interval and offset at the
cut, including equality, and when terminal status becomes visible relative
to the prefix and releases. Keep old-session recovery consumable by its
drain owner until retirement. Never amend a published batch. Reject
plans that cannot deliver recovery within the declared loss bound.

For I03/I05 and R210, the five-record example already fills 64 bytes.
Specify one count with a normal limit of five plus two reserved tail
positions, or an equivalent ordered handoff. Seven records plus count
take 88 bytes, 128 rounded alone. Validate an entire incoming report
against normal space before updating held state. Recovery needs the
maximum simultaneously held channels across intervals, including a
button pressed in an earlier batch. At loss offset 9 append releases
after all accepted ties. If detach follows publication at offset 31,
use a reserved next eligible batch at offset 0, with no reopened session
overtaking it. Budget that storage, consumer visits and status delivery.
This gives HID and browser cancellation the same trace without adding
a second public record or a release check per sample.

## P2 · Material · Close the control output loss case

Extend “HAL applies declared limits and safe idle on loss” for P22
and R233. Specify whether an empty valid output batch holds the prior
level and distinguish a missed batch from that empty batch. Require
the plan to bound queued edges, cancellation or drain, and time to
safe idle. Give the idle transition precedence over revocable old
edges. Include irrevocable work before the final idle write. Report
unreachable outputs if physical loss prevents confirmation.

A gate can rise at offset 31 with its fall due next block. Drop that
block, then deliver a previously armed high edge after a software idle
write. Session invalidation alone cannot keep the pin low. Reject a
strict path unless the adapter can suppress that edge or restore idle
after it within the bound. Charge the actual peripheral and service
work at the HAL owner. No ticket per edge or PB polling. Preserve the
draft's same-offset pair only on sinks able to realize both transitions.

## P3 · Material · Bind byte storage to typed PCM before admission

Qualify README storage step 3 and the examples.cpp Page declaration.
An exact read into Byte[2048] establishes byte extent. D01 requires a
live typed array for Lane access. State the pinned object's PCM encoding,
channel order and byte order. For the direct example use a live array
of 32 mono lanes with a permitted HAL representation write and prove
native compatibility, alignment, coherence and disposal before granting.
Otherwise decode into a separately budgeted typed destination before
publishing readiness. Never infer typed access from equal sizes.

For P11/P24, 2048 bytes at block 13 could be exact yet byte-swapped.
Replay a known signed sample on matching and opposite byte orders.
The direct path adds no copy. A staged path can require another 2048
bytes and 1024 conversions before first demand at block 32. Include
conversion in the service bound and retire staging after the last read.
Preserve the removal case with zero usable bytes after partial failure.
This is one offline compatibility check shared by simulated and DMA
providers, with no format branch inside the sample loop.

## Checks and replay

Host C++17 syntax and assertions passed with the pinned headers and
`-Wall -Wextra -Werror -fsyntax-only`. Cases above are manual admission
checks and source estimates. Replay on Linux/Pi, browser, RP2040 and
RP2350 Arm/Hazard3 alongside independent audio/MIDI during storage busy,
stale completions and partial strided tile repaint. No timing or hardware
qualification.

For Circuit Tracks and Rhythm retain the same prepared ranges and
ownership checks. At frame 7000 (block 218, offset 24) require validated
replacement PCM for the final eight samples. Preserve the distinction
between an empty mapping, failed preparation and late service. V08 should
compare PC/WASM cuts, lane B, Tracks chords, stale releases, control
ties and the 31/32 transition with both ranges pinned. Keep parsing and
restricted export outside HAL. No profile-specific device contract.
