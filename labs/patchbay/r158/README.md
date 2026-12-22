# R158 · One patchbay for the player

Copy **graph.hpp, maps.hpp, adapters.hpp, project.hpp** together. No library, heap, OS, exceptions or C++20 needed. Run `make check sanitize` with C++17. See [example.cpp](example.cpp) for the call sequence and [tests.cpp](tests.cpp) for callback bodies. All output is digital.

## Connect the player

1. Keep one `r158::Graph g(callbacks,48000)` on the dispatch thread. Stage `Project`, `Graph::Audio` and save bytes outside the interrupt stack. With no ports, `g.play(1,{frame,0x90,60,90})` already reaches the music callback. Pair it with a release. Pass absolute uint64 audio frames, equal timestamps in call order. Split renders at event boundaries. Use a single advancing clock across restart of the transport.
2. On discovery, choose a stable 32-bit nonzero project key for each selectable role. Match by user assignment or confirmed device and port, never arrival order or a recycled address. Call `attach(Info,IO,ticket)` with a **fresh zeroed ticket**. A virtual role and an attached role can coexist under different keys, or swap at one key after detach. Give ports that return into each other the same nonzero group. Use distinct groups for independent ports. Each role can combine capabilities, e.g. MIDI input and output. Use a separate role for panel traffic.
3. Enumerate `g.patch().port[0..count)` and look up `g.view(key)` for advertised capabilities, path, session ticket, activity and reason. Absent saved roles retain their assignments. Report permission, host role, bandwidth or other constraints in `Info.blocked`. A blocked discovery with a nonzero ticket is visible and must be detached before retry. A conflict or cycle refuses the binding. Keep IO context alive until detach returns. Never reuse callbacks with a new ticket.
4. Send raw short bytes through `receive(ticket,{frame,status,a,b})`, zero unused bytes. Use `incoming` for one USB MIDI 1.0 packet, `packet` for output or a `Decoder` per serial stream. Preserve lengths via `length(status)`. Reset decoders and drop queued input and output in IO.reset on Panic and disconnect. No SysEx or MIDI 2.0. Feed internal producers via `play(cable,event)` with the channel nibble cleared. Their owner handles their releases.
5. The music callback gets one-based cable and neutral event only. Advance R159 to its frame, then hand enabled musical events to the slot. Dispatch System separately even on an unloaded cable. Handle raw APC controls via Panel, LED triples via `feedback`, panel loss via Player.lost. R156/R157 can also consume raw surface gestures ahead of the graph and queue their neutral output for `play`. Choose one musical input path per gesture. Callbacks are synchronous, reentry returns Busy. Drain queued actions after return.
6. On loss call `detach(ticket,frame)` before discarding the context. Incoming keys still down produce ordered Note Off then pedal up on their current mappings. The boundary remembers physical presses. Inside, merged unisons are simply ordered attacks and releases. Isolate parts on different cables when independence matters. No chase. An absent external receiver cannot be silenced until it returns. On confirmed return retire its previously touched channels with CC64, 120 and 123 before new playing. Reserve these channels for the rig.
7. Invoke `panic(frame)` and clear all producer queues, voices and effects via Player.panic. Audio sinks receive zeros while paused. Panel commands still work. MIDI delivery failure or more than 96 outstanding boundary presses enters Panic. Retry `resume(frame)` after transport space returns. An effect or panel callback must obey its own time and memory limits.

## Edit, save, restore

Copy `g.patch()` to scratch, edit, then `g.apply(candidate)`. Slot 1 starts enabled. Assign the kit to 10. Membership uses `bit(1..16)`, port indices use `at(0..15)`. Input `in.cables[channel-1]` defaults to the same numbered cable. Set its bitmask to zero, one or several destinations. Set output `out.channels[cable-1]` to fresh channels. Route System separately via in.system and out.system. Set `thru` and `thruSystem` to destination port masks for direct unchanged forwarding. Activity shows even unmapped input. Read then clearLights. A zone filters key range and transforms pitch and attack velocity per cable.

Load and validate resources outside the graph. Use Player.admit as a pure check on slot and effect masks. Only swap prepared player state on successful apply. Wired notes or pedals block changes to their mapping until release. A transaction generates no MIDI. Keep bound indices and roles stable, including output reset obligations. Conservative cycle detection rejects even potential return paths through known aliases. Declare external loops explicitly at discovery. The graph cannot infer hidden physical wiring.

`save(g.patch(),bytes,capacity)` returns section length or zero. `load(bytes,length,scratch)` checks PB01, length, CRC32 and structure before `apply`. Maximum 1,526 bytes little endian. Only logical settings persist. Never restore tickets or live notes. Restore before binding on a new target. Four optional `store` entries select port indices. Feed `storage(i)` to `access` on a service turn for exact byte ranges within an already selected object. File ownership, naming and streaming stay with R161. Read-only roles decline writes.

For audio, bind Capture.pull and Playback.push callbacks, interleaved stereo signed PCM16 at the project rate. `render(start,1..48,scratch)` pulls each routed input once, sums up to 32 mono links with signed Q8 gains, applies the destination effect ID to a wide stereo sum, then saturates. `stereo` adds two links. Keep the rack advancing once even if its capture is unpatched. Reuse an already rendered block if needed. Missing capture gives zeros. A failed transfer sets missedIn or missedOut by port and advances time. No automatic retry of stale audio.

## R164 integration and replay

| Entry | Reuse |
| --- | --- |
| [rack_adapter.hpp](rack_adapter.hpp) | Include the R159 runtime directory. Construct RackAdapter first, then Graph from its player(). Register one Capture using capture(). Call the adapter's render for each block so an idle or muted rack keeps time. Set its system callback to receive Clock separately. |
| [concert.cpp](concert.cpp) | Working R159 caller. Build engine.cpp as one C++20 translation unit and the caller as C++17. Replace the private PCM buffer with the target sink. |
| [usb.hpp](usb.hpp) | Optional R79 C++20 bridge. Mount the descriptor with Hub.attach. Enumerate options via usb::describe. Open one Binding per selected cable or direction. Pass the original lease and packet to complete. Quiesce the transport, close bindings, then detach the Hub epoch. |
| [performance.cpp](performance.cpp) | R79 discovery, simultaneous MIDI rack leases and R64 rendering, including a changed address and late completion. Replays captured descriptors with synthetic player traffic. No physical devices. |

R159 kit activation needs both rack.enable(10) and the graph slot bit. A disabled bit silences delivery and leaves the assigned page in memory until the host disables it on the rack. Preflight compound changes at a render boundary. The adapter passes the rack's latest refusal status back via last and counts refusals. Display these on the controlling surface. The adapter supports R159 instrument inserts, with no additional playback insert installed. For other effects provide Player.effect and a matching admission callback as in performance.cpp. A rack cursor mismatch stops dispatch. Advance the rack to the input frame before delivering each event.

In the staged folder run `sha256sum -c --quiet SHA256SUMS`, then `./example`, `./concert`, `./performance` or `node performance.js` on a compatible Linux host. The scripts do not open audio devices. For a clean rebuild use GNU Make and GCC with C++17 and C++20.

```sh
make verify
make full-sanitize
make wasm EMS=/opt/emsdk/upstream/emscripten
make arm
```

The staged copy has all source inputs. In the lab checkout, `inputs.py` extracts two local Git pins and the concert target reads the exported R159 runtime, overridable via R159. Run `bash stage.sh /path/to/fresh/folder` in the committed checkout for an independent bundle. It checks R159's manifest and exports only the runtime, the small replay dependencies and this handoff. The checked-in lab page includes a summary under the signal log.

## Observations

- [Replay](results/replay.txt) compares every event and both stereo channels for 48,000 frames per pair. Start C4 at frame 0, E4 at 2,400, G4 at 4,800. Sustain at 7,200. Release E4 with velocity zero at 9,600. Disconnect at 14,400, sending the two remaining releases before pedal up. Reopen at a new address. Reject the old lease. C5 on at 26,400, off at 31,200. Ten events, identical within each dry and filtered pair. Native and Node WASM reports match. Filtered audio ends at frame 40,770, dry at 40,793. At the R79 64-byte transport limit the captured headset offered two paths, neither eligible. The Studio Zero capture offered seven with five eligible. No physical throughput claim.
- [Concert](results/concert.txt) compares every stereo frame after a PB01 save and reload, using virtual input then a DIN byte replay. One split routes low notes up an octave to Tines, high notes to Cascade and pads on channel 10 to Kit. A held patch needs time to drain. A fourth slot exhausts a three-page pool. Both refusals preserve the existing patch. Disconnect at frame 4,813. Panic at 37,211 through 39,718 inclusive, then new playing. Last nonzero frame 46,094. All tests are offline. No private recordings, speakers or USB hardware.
- [Arm objects](results/arm.txt) cover the portable entry points with GCC 12.2.1, thumb, soft float, Os. Graph 2,960 B plus optional audio scratch 3,652 B, staging project 1,676 B, save buffer 1,526 B and serial decoder 4 B. Object text 9,420 B on M0+ and 8,950 B on M33. Stack entries are individual functions. Transport, player, full linked sizes, execution times and hardware behavior are outside these measurements. The large PCM comparison buffers are test-only.
- The host and sanitizer runs include R151 maps, unison merging, 16-channel Thru, raw panel separation, all short System lengths, split maps, pedal ordering, alias and indirect loop rejection, capacity, refused edits, stale tickets, backpressure, Panic, audio fan-out and summing, clipping, missed transfers, RAM and temporary files. Every single-byte low-bit flip and every truncation of the maximum PB01 section is rejected.

## Provenance

R151 maps and tests originated in `/mnt/data/minimidi-channels/maps` (original header SHA256 `5cf4688484c5851ccc4936d769301b0048a8d521818bf3f18b369cb0dfcc7a86`). Scoped and widened to 64-bit time. R87 informs the release and discovery workflow. The new graph keeps the project portable without carrying R87's sender tag through the merge, following ADR 0010. Instrument voice allocation remains with the player under ADR 0011.

R79 USB inventory and fixtures come from labs/usb-descriptors 97f1ab776e316d091a9bd4c6cc6e510b682b0180. R64 Soft Keys and the Studio tables come from 178443a1155736b2960c260080ef30865a5a277e. R159 rack comes from labs/dsp-vm 02345b589855a09faf791e63d8e8b2844d91c57b. Retain the accompanying repository license, GridPico license and DSP notices.
