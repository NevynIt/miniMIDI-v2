# D02 runtime review 1 — changes

The single 51-event format works for the demonstrated 48-event expansion and three controls. Four 64-byte cells are the minimum for that prefix plus count. Keep the port, offset, raw zero-velocity release and checked append. One material issue remains in the proposed overflow path.

## Ordered delivery at 52 (material)

In the draft example, merge(burst,controls) fails after adding the fourth control. The README directs the same sink to take the two original windows. Checking aux[3] proves retention only. Walking burst first puts the offset-zero controller after offset 30. Walking controls first puts offset-31 releases before attacks. Reusing the previous mix alongside controls duplicates three events. My client also found the old two-event output still readable after rejection, as promised. No public operation traverses the two originals in stable order beyond capacity.

Delete this fallback for a single ordered input. Admit only if the combined worst case including releases fits 51. Demonstrate rejection before attacks for the proposed 52-event plan, with the smaller accepted case unchanged. Keep the documented bounded live staging or explicit fault and owner cleanup for unexpected ingress. This needs one planner sum and removes any extra playback traversal. If retaining the two-input fallback, supply a header-owned stable traversal and test all 52 once, including ties and the final release. Estimate two indices, up to 51 head comparisons and 52 sink visits, with no scratch record copies. Charge those visits to the sink. R225 atomic expansion and R242 reserved releases make this a real admission distinction. R256's 129 releases cannot be assumed to fit even two windows.

## Entry and storage costs

* **Minor, grouped scheduling.** Arm GCC 12.2.1 Cortex-M33 -Os object bodies were 72 bytes for schedule<4,1>, 40 for locate, 188 for append and 144 for merge. These are code sizes. The schedule body calls locate and append. For a known same-block chord resolve D01 edit once after checking the horizon, preflight room and append in offset order before publication. Estimate nine fewer resolutions for ten notes with no new API or planner variant. Keep schedule for isolated absolute cues.
* **Minor, routing.** Fanout by const reference adds no copies. Each select scans up to 51 and writes five logical bytes per match. Prefer binding the shared view where all events apply. A left fold of four windows sized 48,1,1,1 writes 150 records across three merges. For fixed source order merge the three small adjacent sources first, then the large left source. Stable ties survive and writes drop to 56 (280 versus 750 logical bytes). Same two scratch windows, fixed offline grouping, no runtime sorting. Budget consumer work independently of voice count.
* My four-slot track clears 1024 bytes at preparation, 256 per ordinary advance (384000 bytes/s at 48 kHz), up to 1024 on recovery. Include the observed memset dependency, stack and bank contention in internal SRAM admission. Use count-only clear after last reader for direct batches. Duplex endpoint payloads occupy 512 MIDI or 144 serial bytes plus metadata. Detach resets both directions, so budget those writes outside playback. Raw operations loop over up to 64 bytes with masked indices. A full command handed through write and read moves its bytes twice.
* Endpoint access checks session once per batch. End views before detach. Serialized use needs no locks or waits. Concurrent IRQ/DMA adapters must separately budget staging copies, publication and return synchronization, FIFO service, bus delays, cancellation and confirmed retirement. A generation check cannot revoke a pointer. Include pending note cleanup and quiescence before rebinding. R209 queue behavior and R278 reduced lanes give no general deadline guarantee.

## Reproduction

I ran the independent client before opening the draft demo or research. D02's D01-listen prerequisite ddf8575bb5a8ba5f745f234f2167a1013cba664c pins the same approved D01-final below. From repository root with GCC 12.2.0 host and standard headers only.

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
h=6ed657eae10ef4eda6f2d2c0b00bffba95d2bb24
src=$c/D02/reviews/runtime-1/client.cpp
mkdir -p "$t/D02/v1" "$t/D01/final"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$c/D01/final/contract.hpp > "$t/D01/final/contract.hpp"
git show "$h:$c/D02/v1/contract.hpp" > "$t/D02/v1/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$t/D02/v1" "$src" -o "$t/client" && "$t/client"
arm-none-eabi-g++ -std=c++17 -Os -mcpu=cortex-m33 -mthumb -I"$t/D02/v1" -c "$src" -o "$t/probe.o"
arm-none-eabi-nm -SC "$t/probe.o"
arm-none-eabi-objdump -drC "$t/probe.o"
git show "$h:$c/D02/v1/examples.cpp" > "$t/D02/v1/examples.cpp"
(cd "$t/D02/v1" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
```

Both host exits were zero. Client then demo printed

```text
release=1 retrigger=111 port=7
full=1 preserved=2
stale=1 tx=0
chord 10 merged 16 velocities 0/91 routed 12
burst 48 full 51 retained release 48
Tracks chain 31/0 seed first 1 seed first 0 flip offset 24
Rhythm chain 31/0 seed first 1 seed first 0 flip offset 24
reply OK session 1 -> 2 pending 0 other port 4
```

My chord ended at frame 127. After wrap the release at 128 preceded the equal-offset live retrigger. The expired cue failed. Reconnect discarded pending TX and rejected stale access. Tracks and Rhythm correctly use prepared inclusion and scene boundaries without playback draws. Repeat tie, overflow, reconnect and seeded chain checks on desktop, WASM, mobile, Pi and RP2040/RP2350. V08 still needs repeated flips, missing hits and independent sustained voices. No physical timing or concurrent execution tested.
