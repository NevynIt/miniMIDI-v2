# D02 draft · Play a chord without losing its release

Two keyboards reach one instrument and a recorder. A sequencer adds timed notes. A separate serial console asks the player to start. Try [examples.cpp](examples.cpp) with [contract.hpp](contract.hpp).

    keys RX ──┐                   ┌─ instrument
              ├─ ordered merge ───┤
    pedal RX ─┘                   └─ recorder
    score → D01 future windows → scheduled input
    CDC RX → command owner → CDC TX

From this directory, GCC 12.2.0, standard headers and the relative include ../../D01/final/contract.hpp only.

```sh
c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo
./demo
```

Observed output, also identical under UBSan and Node/WASM

```text
chord 10 merged 16 velocities 0/91 routed 12
burst 48 full 51 retained release 48
Tracks chain 31/0 seed first 1 seed first 0 flip offset 24
Rhythm chain 31/0 seed first 1 seed first 0 flip offset 24
reply OK session 1 -> 2 pending 0 other port 4
```

## Connect two ports

This excerpt from main uses the minimidi namespace. CHECK exits nonzero on failure.

```cpp
constexpr auto ok = Delivery::ok;
Endpoint<MidiWindow> keys(10), pedal(11);
const auto k = keys.attach(), p = pedal.attach();
auto* a = keys.access(k);
auto* b = pedal.access(p);
CHECK(a && b && !keys.access(p));
constexpr Byte chord[] = {36,43,48,52,55,60,62,64,67,72};
for (Byte note : chord) CHECK(a->rx.append(1,{0x90,note,96}) == ok);
```

Prepare one owner per independently detachable function. The registry assigns a unique nonzero ID. An empty Session means attach failed (bad ID, already live or generation exhausted). Bind each endpoint ID, generation and physical cable to a unique local port in 0–255 within the graph. Preserve the binding until all its traffic retires. One multi-cable endpoint may interleave ports in ingress order. Use the same port for distinct sources only for deliberate identity collapse. Feedback follows the inverse binding. No physical device lookup per note.

Each 32-frame interval is half open. HAL finishes RX before Engine readers. Engine finishes TX before HAL reads it. Use one stable owner clock, accept each direction once in increasing block order, publish an empty window for silence and clear after the last reader. Delayed consumers need D01 tracks or separately budgeted staging. The direct pair has no backlog or independent clock validation. Only the serialized owner touches it. For concurrent drivers stage data externally and synchronize both publication and retirement as in D01. Do not retain access pointers across detach.

Value-initialize standalone windows with braces. Message fields are status and two data bytes. Supply zeros for absent bytes. length derives the original length from defined short statuses. Invalid data, padding, unsupported statuses and offsets outside 0–31 fail before mutation. The HAL call omits timing and retains arrival order. The offset byte defaults to zero for batch playback. Local scheduling uses it for exact frame positions. No arrival timestamp, voice ID or clock conversion per sample.

The ten notes fit together. Velocity-zero Note On for 60 and its retrigger stay distinct, followed by sustain, program, clock and song position from the right input. merge replaces a separate output in ascending offset order, left before right at ties, stable within each input. For more sources use a fixed left-to-right plan and alternate scratch destinations. Hold the same const view for fanout. select copies only matching events to a separate destination and keeps their port. Consume indices below size only. Reject aliasing of destination and input. Route changes take effect at the selected boundary without synthesized cleanup.

## Prepare a burst and handle pressure

One attack can expand to three outputs. The example uses 16 prepared triads at offsets 0, 2, …, 30. A controller at 0 and release then restrike at 31 fill the other three places. A further release fails explicitly. A 52-event merge leaves the previous result and both inputs intact. Discard the unpublished candidate and use the two original windows as separate pre-admitted inputs to the same sink. Never deliver the old mix as well. If the sink cannot accept both, reject the plan before playback.

Every producer must budget pending releases, sustain and repeats before accepting attacks. Inspect room or build a private batch and commit only after all appends and destination checks succeed. An append rejection retains its prefix, without rolling back earlier calls. For live pressure retain the rejected message and subsequent order at the first bounded staging point. Retry only with explicit latency allowance and no replay of accepted events. A missed deadline, lost ingress or exhausted staging requires a reported fault and affected-owner release or Panic. Never ignore a failed release. Panic silences and clears queued and live musical windows including history after safe retirement. Resume starts fresh. Control communication stays available.

## Time the next pattern

Use D01 Track<MidiWindow,8,2> for eight fixed windows with two future positions. schedule accepts absolute audio frames in the current or future horizon. Unprepared, busy, past and too-distant slots return unavailable. A decreasing offset inside a window returns unordered. Inspect a slot once, then walk its sorted prefix. Ordered appends to different slots need no global sort. Use D01 edit directly for intentional history changes. Editing history does not retransmit it.

The example puts a release at frame 95999 and the next pattern's attack at 96000. Advancing exposes offsets 31 and 0 in separate blocks. Both Circuit profiles consume prepared scene and seed decisions. A shifted note at 2000 can be absent while the next at 18000 survives. Hits at 3000 and 7000 both land at offset 24 in different blocks. Preparation owns probability, tempo and chains. No draws occur on retries. See [trace and limits](analysis.md).

## Exchange serial bytes and unplug

Endpoint<ByteStream> gives independent RX and TX queues. GO followed by LF and an OK reply including NUL travel concurrently in storage. Exact reads and writes take a pointer and a byte count. A short read, null pointer or insufficient room returns false without moving either cursor. The example wraps after reading three bytes, fills all 64, refuses another command and drains the original bytes. Framing, partial physical writes and line limits belong to the adapter.

Quiesce both sides before detach. Capture outstanding note ownership for explicit release, stop admitting old traffic, cancel fragments and invalidate any external queues. Detach discards both directions. Reconnect changes generation. Stale access returns null, stale detach fails and the other keyboard stays live. Do not reconstruct an endpoint with a reused identity while stale work exists.

## Budget and dependencies

One window occupies four 64-byte allocation units, 51 five-byte events and one count. D01 clears 256 bytes per ordinary advance or 2048 on full eight-slot recovery. Local clear resets just the count. One append is constant work. A successful two-way merge writes at most 51 records and select examines at most 51. Fanout adds no event copies. One byte operation moves at most 64 bytes. Host sizes are 524 bytes for a duplex MIDI endpoint and 156 for serial including metadata. Plan alignment gaps and helper calls separately. Keep MCU playback code, state, scratch and tables in internal SRAM.

D01-final 1849d20afadfa6b5a44754b4488567036c44d024 supplies the [header](../../D01/final/contract.hpp). D01-listen ddf8575bb5a8ba5f745f234f2167a1013cba664c is the publication prerequisite with identical header. No SDK, allocator, parser, driver, voice policy, universal queue, wire ABI or performance qualification. This draft exercises events. Audible publication belongs to the final page.
