# D02 · Play a chord without losing its release

Two keyboards reach one instrument and a recorder. A sequencer adds timed notes. A separate serial console asks the player to start. Try [examples.cpp](examples.cpp) with [contract.hpp](contract.hpp).

    keys RX ──┐                   ┌─ instrument
              ├─ ordered merge ───┤
    pedal RX ─┘                   └─ recorder
    score → D01 future windows → scheduled input
    CDC RX → command owner → CDC TX

Download D01 contract.hpp into D01/final/contract.hpp and save the D02 sources in D02/final/ under the same root. In the repository the files are already arranged this way. The standalone HTML needs no extra files for playback.

From this directory, GCC 12.2.0, standard headers and the relative include ../../D01/final/contract.hpp only.

```sh
c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo
./demo
```

Observed output, also identical under UBSan and Node/WASM

```text
chord 10 merged 16 velocities 0/91 routed 12
burst 48 ordered 51 separate CC 1 final release count 1
Tracks chain 31/0 seed first 1 seed first 0 flip offset 24
Rhythm chain 31/0 seed first 1 seed first 0 flip offset 24
reply OK session 1 -> 2 pending 0 other port 1
```

## Connect two ports

This excerpt from main uses the minimidi namespace. CHECK exits nonzero on failure.

```cpp
constexpr auto ok = Delivery::ok;
Byte keyPort{};
CHECK(preparePort(255,keyPort) && keyPort==255);
CHECK(!preparePort(256,keyPort) && keyPort==255);
CHECK(preparePort(1,keyPort));
// Two prepared local port numbers. Session and USB cable mapping stay at the edge.
Endpoint<MidiWindow> keys(10), pedal(11);
const auto k = keys.attach(), p = pedal.attach();
auto* a = keys.access(k);
auto* b = pedal.access(p);
CHECK(a && b && !keys.access(p));
constexpr Byte middleC = note<Pitch::C,4>();
static_assert(middleC==60);
static constexpr Byte chord[] = {
    note<Pitch::C,2>(), note<Pitch::G,2>(), note<Pitch::C,3>(),
    note<Pitch::E,3>(), note<Pitch::G,3>(), middleC, note<Pitch::D,4>(),
    note<Pitch::E,4>(), note<Pitch::G,4>(), note<Pitch::C,5>()
};
CHECK(a->rx.room()>=12);
for (Byte note : chord) CHECK(a->rx.append(keyPort,{0x90,note,96}) == ok);
```

Use note<Pitch::C,4>() for middle C. The constexpr helper rejects out-of-range keys at compile time. Pitch::Cs is C sharp. These are MIDI positions with no oscillator tuning assumption.

Prepare one owner per independently detachable function. The registry assigns a unique nonzero ID. An empty Session means attach failed (bad ID, already live or generation exhausted). Bind each endpoint ID, generation and physical cable to a unique local port in 0–255 within the graph. Check the full index with preparePort before converting to Byte. Failure preserves the previous value. The planner checks uniqueness. Passing 256 directly to a byte parameter would already narrow to zero. Preserve the binding until all its traffic retires, including copied future events and completed D01 borrows. One multi-cable endpoint may interleave ports in ingress order. Use the same port for distinct sources only for deliberate identity collapse. Feedback follows the inverse binding. No physical device lookup per note.

Each 32-frame interval is half open. HAL finishes RX before Engine readers. Engine finishes TX before HAL reads it. Use one stable owner clock, accept each direction once in increasing block order, publish an empty window for silence and clear after the last reader. Delayed consumers need D01 tracks or separately budgeted staging. The direct pair has no backlog or independent clock validation. Only the serialized owner touches it. For concurrent drivers stage data externally and synchronize both publication and retirement as in D01. Do not retain access pointers across detach.

Value-initialize standalone windows with braces. Message fields are status and two data bytes. Supply zeros for absent bytes. length derives the original length from defined short statuses. Invalid data, padding, unsupported statuses and offsets outside 0–31 fail before mutation. The HAL call omits timing and retains arrival order. The offset byte defaults to zero for batch playback. Local scheduling uses it for exact frame positions. No arrival timestamp, voice ID or clock conversion per sample.

Access is non-consuming. After the last reader, clear each MIDI direction. The next empty block in the client proves the chord cannot replay. Byte queues persist. The ten notes fit together. Velocity-zero Note On for 60 and its retrigger stay distinct, followed by sustain, program, clock and song position from the right input. merge replaces a separate output in ascending offset order, left before right at ties, stable within each input. For more sources preserve the fixed source order, group adjacent small inputs first where cheaper and alternate scratch destinations. Hold the same const view for fanout. select copies only matching events to a separate destination and keeps their port. Consume indices below size only. Reject aliasing of destination and input. Route changes take effect at the selected boundary without synthesized cleanup.

## Prepare a burst and handle pressure

At preparation check MidiWindow::fits(leftWorst, rightWorst) for every ordered sink. The example rejects 48 + 4 before admitting any attacks. There is no ordered fallback that simply reads both lists. An independent destination is legal only when it needs no ordering relative to this sink.

The client resolves one future D01 slot for all 16 triads, checks room for 48 and appends at offsets 0, 2, …, 30. A rehearsal fills the remaining three places with a CC, release and restrike. A fourth append fails. A 52-event merge leaves the old mix intact but unpublished. The accepted plan selects port 4 for an independent display and merges port 3's three edges with the burst. At offset 31 the instrument receives release 44, retrigger 44, release 48, in that order. The client counts the final release exactly once. If that CC must affect the notes in order, reject the plan.

Message::release classifies note releases only. Every producer must budget pending releases, sustain and repeats before accepting attacks. Inspect room or build a private batch and commit only after all appends and destination checks succeed. An append rejection retains its prefix, without rolling back earlier calls. For live pressure retain the rejected message and subsequent order at the first bounded staging point. Retry only with explicit latency allowance and no replay of accepted events. A missed deadline, lost ingress or exhausted staging requires a reported fault and affected-owner release or Panic. Never ignore a failed release. Panic silences and clears queued and live musical windows including history after safe retirement. Resume starts fresh. Control communication stays available.

## Time the next pattern

Use D01 Track<MidiWindow,8,2> for eight fixed windows with two future positions. schedule accepts absolute audio frames in the current or future horizon. Unprepared, busy, past and too-distant slots return unavailable. A decreasing offset inside a window returns unordered. Inspect a slot once, then walk its sorted prefix. Ordered appends to different slots need no global sort. Use D01 edit directly for intentional history changes. Editing history does not retransmit it.

The example puts a release at frame 95999 and the next pattern's attack at 96000. Advancing exposes offsets 31 and 0 in separate blocks. Both Circuit profiles consume prepared scene and seed decisions. A shifted note at 2000 can be absent while the next at 18000 survives. Hits at 3000 and 7000 both land at offset 24 in different blocks. Preparation owns probability, tempo and chains. No draws occur on retries. See [trace and limits](DECISIONS.md).

## Exchange serial bytes and unplug

Endpoint<ByteStream> gives independent RX and TX queues. GO followed by LF and an OK reply including NUL travel concurrently in storage. Exact reads and writes take a pointer and a byte count. A short read, null pointer or insufficient room returns false without moving either cursor. The example wraps after reading three bytes, fills all 64, refuses another command and drains the original bytes. Framing, partial physical writes and line limits belong to the adapter.

Quiesce both sides before detach. Capture outstanding note ownership for explicit release, stop admitting old traffic, cancel fragments and invalidate any external queues. Detach discards both directions. Reconnect changes generation. Stale access returns null, stale detach fails and the other keyboard stays live. Do not reconstruct an endpoint with a reused identity while stale work exists.

## Budget and dependencies

One window occupies four 64-byte allocation units, 51 five-byte events and one count. D01 clears 256 bytes per ordinary advance or 2048 on full eight-slot recovery. Local clear resets just the count. One append is constant work. A successful two-way merge writes at most 51 records and select examines at most 51. Fanout adds no event copies. One byte operation moves at most 64 bytes. Host sizes are 524 bytes for a duplex MIDI endpoint and 144 for serial including metadata. Plan alignment gaps and helper calls separately. Keep MCU playback code, state, scratch and tables in internal SRAM.

D01-final 1849d20afadfa6b5a44754b4488567036c44d024 supplies the header. D01-listen ddf8575bb5a8ba5f745f234f2167a1013cba664c is the publication prerequisite with identical header. No SDK, allocator, parser, driver, voice policy, universal queue, wire ABI or performance qualification. See [decisions](DECISIONS.md) and [checks](CHECKS.md).

## Listen to the merge

On the page, Play starts a 125 BPM loop. Gold marks the chord port and mint marks a second melody port. Shorten the chord to one sixteenth to hear the gaps. At four sixteenths the previous chord releases at the same instant the next attacks. Toggle the melody to isolate the chord. Mute keeps time and Stop returns to the beginning.

The separate [listening client](listen.cpp) uses D02 append and merge to drive two banks of simple triangle voices. The opening chord uses all ten keys in the console example. Each step starts with one ordered MIDI window at offset zero. The remaining 179 blocks contain no events. Velocity zero releases the melody. The last chord tapers to silence and the repeated bar starts with fresh voices. This demonstrates event order, not a production synth.

WASM renders two signed PCM16 planes at 48 kHz. JavaScript mixes them, applies 0.32 master gain and loops a Web Audio buffer. Changes crossfade over 8 ms at the same phase. The highlights follow the audio clock. Bar preparation happens on control changes, outside the audio callback. The HTML embeds WASM and JavaScript. See CHECKS.md for rebuild instructions.
