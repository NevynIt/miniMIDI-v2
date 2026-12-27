# D01 refinement · Play a click, then edit its echo

Schedule a click two blocks ahead. Let the recorder hear it, then change what the delay reads from history. Both taps share the edit. The recorded sample stays as heard.

    sequencer → eight fixed PCM windows → monitor + recorder
                          ↑                     ↓
                     history edit          external output

Run [examples.cpp](examples.cpp) beside [contract.hpp](contract.hpp). No external header, SDK or extra include path is required.

```sh
c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo
./demo
```

Observed with GCC 12.2.0, also at -O2 with undefined behavior sanitizer

```text
click 12000 history -6000 -6000 range rejected 1
disjoint rejected 1 reuse blocked 1 recycled 0 stale rejected 1 input 9000
short input 600 -600 old tail 0
Tracks pinned 4000 flip 8000
Rhythm pinned 4000 flip 8000
```

## Wire once, resolve once per job

The example uses this connection (error checks in the linked executable).

```cpp
alignas(64) Pcm arena[8];
Track<Pcm,8,2> song;
CHECK(song.prepare(arena,6));
const auto& monitor = song;
const auto& recorder = song;
auto click = song.edit(2);
CHECK(click && click == &arena[0]);
click->sample[11] = 12000;
```

* Offline, bind exclusive live arrays. N is a power of two, F < N, and each trivial window occupies a multiple of 64 bytes. Invalid types or geometry fail compilation. Preparation clears storage and rejects a second binding or an unrepresentable horizon. Use separate planar tracks for stereo. Static scratch, value banks and immutable tables stay typed arrays or const references with no clock or descriptor. Reserve rounded whole cells, keep padding private and validate placement, alignment, extent and disjointness in the plan.
* On the owner core, advance to the job's absolute block snapshot. Each reader chooses its own signed displacement and frame. Resolve again each job. At block 6 the legal range is −5 through +2. Both −6 and +3 alias legal slots if masked prematurely. Null rejects them. Block 8 frame 11 is absolute frame 267. At 9, replace its history sample with −7000 and add 1000 with saturation. Later taps see −6000. Direct indices require 0–31. Crossing a boundary requires resolving the next window.
* At block 13 the outgoing read still owns block 8. Advancing to 14 would clear it for 16, so advance fails without mutation. After retirement, retry against actual time. A late duplicate completion cannot publish the new input. The input stays hidden until completion. Failed receive clears the interval. A missed deadline needs separate endpoint policy even if a later read succeeds.
* For either Circuit profile the example stages two synthetic one-block sample heads in distinct slots. Hold the old one until its last user retires, flip to the second, then simulate failed replacement. For long assets bind immutable arrays by generation, retain old storage until every dependent voice and transfer retires. Do not rotate a sustained asset out from under playback. This tests lifetime only. See [review decisions and replay](responses.md).

## Short input over recorded history

At block 17 the device replaces block 16, which still contains 9000 at frame 11. The mock adapter supplies two frames with aggregate initialization. C++ zero-initializes the other 30. The client checks every trailing frame after publication.

```cpp
auto packet = song.receive(-1);
CHECK(packet.data);
*packet.data = Pcm{{600,-600}};
CHECK(song.complete(packet.ticket,true));
```

Successful receive means whole-window replacement. The adapter must supply all logical fields including valid event counts and any silent PCM tail. Budget padding at the source. If it cannot supply a complete window, retire with false once quiescent. A true return from complete acknowledges the ticket even in that case. Use edit for intentional partial changes. The track cannot infer coverage from a pointer.

## Ownership and cost

Reject plans with overlapping external transfers on one track, even to distinct slots. Increasing slots cannot remove that restriction. For block B prove retirement including return publication before the next submission, any conflicting access (first read for input), and the advance to B + history + 1. Include IRQ and service delays. Drain duplicates before address reuse because serials restart with a new object. Require each format to test that Window{} means empty. Check actual device alignment, bank and SRAM reachability offline.

One scheduler serializes descriptor operations. Finish all local views before submission or advancement. Never bypass through the backing array. One external transfer per track may coexist with local work elsewhere. External reads allow shared reads. External writes exclude all local access to that interval. Treat tickets as opaque and drain callbacks before destroying a track or restarting an epoch. Null transfer data means no submission. Completion returns whether retirement was accepted. Serial exhaustion refuses new submissions.

Publish the pointer and ticket through a release/acquire channel to another core, return completion through the reverse channel after last access. Only the owner calls complete. HAL must establish DMA visibility, barriers, cache maintenance where applicable and confirmed quiescence even after cancellation. A timeout alone cannot release storage. Plan completed inputs and sufficiently early outputs including FIFO, bus and service delay. On conflict report a fault, silence or skip the affected path and reconcile later without waiting or processing a stale clock.

At 48 kHz one mono window is 64 bytes per 666.67 µs, eight use 512 bytes. Measured descriptor 32 bytes in the Cortex-M33 object, 40 on the host. Plan 544 bytes mono or 1088 stereo on this Arm ABI before alignment gaps, tickets and endpoint storage. No reader state in the track. Per port expect bounds and ownership comparisons plus masked indexing. Zero sample synchronization, allocation or implicit sample copies. Clear min(elapsed,N) windows, budget full recovery separately. One independent track per active lane. No generic allocator, lock manager, wire ABI, driver, asset manager, event format or timing guarantee.

Arm GCC 12.2.1 compiled the client object with
`arm-none-eabi-g++ -mcpu=cortex-m33 -mthumb -std=c++17 -Os -Wall -Wextra -Werror -c examples.cpp -o /tmp/d01v2.o`.
`arm-none-eabi-nm -u /tmp/d01v2.o` showed memset, printf and __aeabi_unwind_cpp_pr1. Audit linked clear helpers and SRAM residency before admission. Only the host executable ran.
