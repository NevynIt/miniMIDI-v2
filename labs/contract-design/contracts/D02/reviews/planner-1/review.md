# D02 planner review 1 — changes requested

Keep the common 51-event window. Resolve how a single ordered sink handles an oversized merge and put the essential lifetime rules in the public header. The ordinary path worked from the header alone.

## 1. Ordered release delivery at capacity — material

MidiWindow::merge (line 54) correctly refuses 48 + 4 without mutation. The demo then aliases controls as aux and checks the fourth event. The README proposes consuming both originals at the same sink. Neither proves ordered delivery. Reading burst first puts the offset-0 CC after offset 30. Reading controls first puts offset-31 releases ahead of attacks. Reusing the previous mix and controls duplicates the first three controls. A provider would have to invent a second merge algorithm or a special sink interface.

Simplest edit: reject that single ordered sink plan before playback. State that separate inputs suffice only for independent destinations with no shared order requirement. Show an admitted alternative with the CC routed to an independent control consumer during preparation and the remaining three events merged with the 48. Check that the final release reaches the ordered sink once, after the retrigger, and that no stale mix is published. If simultaneous ordered consumption of 52 is a requirement, expose one bounded ordered traversal in the header and test it instead. Do not silently delay offset 31 or add a larger record variant.

Admission must sum simultaneous expansions, pending releases, sustain and repeats at each shared sink before accepting attacks. The matrix's 48-event MSP burst leaves three places. R256's 129 releases need at least three empty windows if latency allows, otherwise require the stated owner silence policy. A static rejection adds no PB work. A two-input traversal costs up to 102 visits and needs a separate sink budget. My full append and failed merge confirm prefix and destination preservation only. Live ingress still needs bounded retention or an explicit fault and owner cleanup.

## 2. Endpoint and publication lifetime — material usability

Endpoint::access (line 135) exposes a mutable Pair for both stream types. From the header alone I could not tell who clears MIDI, whether a second access consumes it, or when a local port may be rebound. A second block can replay old attacks. Worse, an event copied to a future D01 slot still carries just the port after detach. Rejecting the old Session does not invalidate that copy. R257 isolation and R223 stranded releases make the distinction consequential.

Move the concise README rules beside Pair and access. Engine reads RX and writes TX. Access does not consume. Publish each MIDI direction once per block including empty blocks, then clear after the last reader. Byte queues persist across blocks. End views before detach, retire or invalidate staged events and release affected ownership before reusing the port. Tie this to D01 completion for borrowed views. Add a two-block smoke check showing silence after clear and an unrelated session surviving detach. This is one offline lifetime rule across HAL and virtual sources, no per-event generation or per-reader state. A local clear writes one count.

## 3. Route narrowing — minor with valid prepared bindings

A dynamic unsigned 256 passed to append became port 0 before validation under the required warning flags. The probe characterizes this out-of-contract input explicitly. The same Byte boundary exists in select and schedule. Document checking the full registry index before conversion, including uniqueness and the 256-port limit. Prefer a checked setup conversion once if shared binding code needs it. Keep the compact Byte on the hot path. Test 255 and 256 at preparation. The header should also say that release() classifies note releases only, since sustain-up still needs capacity.

## Composition and evidence

The matrix justifies three raw bytes, port and offset. Status implies length. One count and 51 five-byte events occupy 256 bytes. Three cells fit only 38. Keep one format across sequencer, transforms, CV and voice adapters, implicit offset zero for HAL and explicit scheduling for local cues. Keep distinct byte queues for NUL-bearing traffic and external fragment state for SysEx. Session identity stays at the edge. No additional parser, profile tag, queue variant or allocation dependency is warranted.

Budget up to 51 record writes per successful binary merge, alternating 256-byte scratch destinations for repeated merges, and no copies for shared const readers. An eight-slot D01 lane uses 2048 payload bytes and clears 256 per normal advance. Static endpoint pairs avoid rotation but cannot buffer late consumers. Budget wire throughput, adapter queues and linked SRAM helpers independently. These are operation bounds, not cycle measurements.

Tracks and Rhythm share the 31/0 boundary and offset-24 flip without a profile field. Prepared probability choices must survive retries. Replay exact order, full release handling, detach and fanout in V03 across desktop/WASM, Pi, mobile and RP2040/RP2350 as applicable. V08 still needs R200 missing flips, sustained B, stale releases, independent Tracks chords and compensated remote timing. Host traces establish neither audible playback nor physical service bounds.

## Reproduction

I ran my header-only client before opening the demo or analysis, then added the route characterization and reran. Both executables exited zero with Debian GCC 12.2.0. The v1 narrowing assertion records observed behavior. Change it if the signature starts rejecting wide indices. From the review directory:

~~~sh
pin=6ed657eae10ef4eda6f2d2c0b00bffba95d2bb24
base=1849d20afadfa6b5a44754b4488567036c44d024
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D02/v1"
git show "$base:$root/D01/final/contract.hpp" > "$tmp/D01/final/contract.hpp"
git show "$pin:$root/D02/v1/contract.hpp" > "$tmp/D02/v1/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$tmp" client.cpp -o "$tmp/client" && "$tmp/client"
git show "$pin:$root/D02/v1/examples.cpp" > "$tmp/D02/v1/examples.cpp"
(cd "$tmp/D02/v1" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
~~~

~~~text
route=256 accepted=1 stored=0
badAccepted=0 tie=2,4 offsets=31,0
burst=51 releaseRejected=1 retained=2
staleRejected=1 command=0,7 reply=42
chord 10 merged 16 velocities 0/91 routed 12
burst 48 full 51 retained release 48
Tracks chain 31/0 seed first 1 seed first 0 flip offset 24
Rhythm chain 31/0 seed first 1 seed first 0 flip offset 24
reply OK session 1 -> 2 pending 0 other port 4
~~~

D01 prepare rejected last_block with one future slot. D02 rejected decreasing offsets and expired or too-distant cues. The failed merge left two events. The serial short read consumed nothing. D01-listen ddf8575bb5a8ba5f745f234f2167a1013cba664c pins the same approved D01-final as the draft. It adds no client dependency.
