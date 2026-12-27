# D01 refinement decisions

Both planner (reviews/planner-1/review.md) and runtime (reviews/runtime-1/review.md) handoffs pin draft c742d54533ab58a74031e717c9111e87f3d06916. Use the exact review commits in [handoff.json](handoff.json) with git show for paths absent in this worktree. The [evidence matrix](../v1/analysis.md) still applies. No change to cooperative ordering, frame time or the architecture.

## Planner · changes

1. **Input coverage accepted.** receive grants exclusive whole-window replacement. The v1 example's single store relied on previously cleared storage. Both successful device writes now supply complete windows. The short packet replaces nonzero history and checks the full silent tail. A producer must pad or report failure. This gives every source one rule without a length field, coverage scan or extra unconditional clear. A dishonest success remains undetectable by the track.
2. **Admission and retirement accepted.** The header gives the single outstanding limit across both directions, conflicting access and recycle deadlines, synchronized return, cancellation and callback lifetime. The client rejects a disjoint second borrow and a stale completion during new input. The planner must reject overlaps even on larger rings. The owner skips missed work and reconciles after retirement. Neither a timeout nor a ticket can prove device quiescence. R219 and R278 support endpoint-specific lead.
3. **Composition accepted.** Static slots and future complement history at zero instance cost. The monitor consumes a checked const Pcm reference independent of geometry. Keep five fields and typed directions even for local tracks. A separate local type would save unused transfer state but multiply wiring choices. No stereo variant, runtime format tags or reader leases. Storage extent and type checks supplement offline placement and format-specific empty tests. Static arrays and R269/R279 staging stay outside rotating tracks.

## Runtime · approval with suggestions

1. **Layout accepted.** Group 64-bit fields ahead of pointers. Arm GCC 12.2.1 with -mcpu=cortex-m33 -mthumb -std=c++17 -Os -c compiled a separate probe against each explicit header path. For `unsigned char size[sizeof(minimidi::Track<minimidi::Pcm,8,2>)];` arm-none-eabi-nm -S showed 0x28 then 0x20 bytes. Same operations, eight fewer bytes per Arm track. Host v2 still measures 40.
2. **Resolution accepted.** Cache each successful port result in the client. Re-resolve after ownership or clock transitions. Keep pre-mask rejection and busy checks once per resolution, then direct samples. No claim that a compiler always eliminates repeated calls.
3. **Recovery optimization deferred.** Keep one typed loop, bounded by slots. A PCM-only bulk clear might reduce helper calls on a full turn but adds a special path without measured linked latency benefit. Generic empty values need their typed initialization. Budget 512 bytes at setup, 64 per normal rotation (96000 bytes/s mono), 64 per failed input and up to 512 per catch-up with up to eight clears. Include concurrent lanes, stack and linked SRAM helpers. No cycle qualification.

## Verification and limits

Both first-pass client.cpp files extracted with git show from the handoff pins compiled separately using GCC 12.2.0 and `c++ -std=c++17 -Wall -Wextra -Werror -Ilabs/contract-design/contracts/D01/v2 client.cpp -o client && ./client` from the repository root with temporary client paths. Both exited zero. Planner observed 12000/12000 then 8000/8000, failed input 0 and stale acceptance 0. Runtime observed 30000/30000 then saturated 32767/32767, reuse blocked and stale rejected. See [client output and object checks](README.md) for v2.

Retain R237/R280 receiver-local storage and epoch checks. R275 call and IRQ scopes differ. Include barriers, cache work, bus contention and interrupt return in future admission. Repeat wrap, faults and delayed retirement on desktop, WASM, Pi, mobile, RP2040 and RP2350. Only host execution and Arm object inspection here. No concurrent transport or hardware qualification.

Both Circuit fixtures exercise the same pinned head across replacement. Keep long generations until the last voice and transfer retire, independently of cuts. Preserve unrestricted polyphony. V08 still needs R200 Tracks and Rhythm replay with A flips and missing replacements, stale releases, sustained B and independent Tracks synth chords. This revision concerns memory lifetime only.
