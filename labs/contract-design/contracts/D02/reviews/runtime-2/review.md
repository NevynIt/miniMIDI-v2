# D02 runtime pass 2 — approve

The ordered overflow issue is resolved. Both first reviews pinned in v2/handoff.json trace to draft 6ed657eae10ef4eda6f2d2c0b00bffba95d2bb24. Its listening prerequisite ddf8575bb5a8ba5f745f234f2167a1013cba664c pins the same D01 final used below.

## Independent result

I ran the client before inspecting the example and responses. Compile-time assertions confirmed fits accepts 48 + 3 and refuses 48 + 4. Setup accepted port 255 and rejected 256 without mutation. At offset 12, controller value 25 preceded the tied F♯4 release and retrigger. Filtering preserved the pedal lift at 31. Injecting another release returned full and kept the old 51-event count and source release velocity 42. The old mix must remain unpublished. A wrapped full queue preserved byte 123, refused another byte and discarded pending TX on detach. The new session rejected stale access.

The revised example preflights the ordered input and sends only an independent CC to the display. It checks final release multiplicity and order. If that CC affects the instrument, reject the combined plan before attacks. This removes the ambiguous two-window fallback without adding playback work. Bound all intermediate sums including pedal, repeats and pending releases. Unexpected live pressure still requires budgeted retention in order or reported failure and affected-owner cleanup.

## Runtime review

* The grouped path resolves one future window for 48 checked appends. Two selects scan eight records total and copy four. The final merge copies 51 more, for 275 logical record bytes across split and merge. Direct producer wiring can omit the split. Const fanout shares storage until last use. Fixed adjacent grouping preserves ties and the response's 56 versus 150 record calculation holds.
* Arm GCC 12.2.1 M0+ -Os emitted 188 bytes for append, 174 for merge, 70 for byte write and 64 for read in my object. No memcpy call in merge. The memcpy relocation is in startup/main. Include linked helpers, stack, bank contention, playback code and data in internal SRAM admission. Narrow counters save persistent queue space. Local counter width alone establishes no cycle saving.
* Budget 256 bytes per rotating MIDI slot cleared, 2048 on eight-slot recovery, versus a count reset for local reuse. Duplex payloads cost 512 MIDI or 132 serial bytes before metadata. Each full raw write/read pair moves 128 bytes. Keep detach resets outside playback.
* Check session once per batch. Publish even empty MIDI directions once, clear after the last reader and retain serial bytes across blocks. End views and confirm quiescence before detach. Retire queued future work and release old notes before port reuse. Concurrent adapters must budget staging, synchronized publication and return, FIFO, barriers, DMA cancellation, IRQ and owner service. No playback waits or implicit thread safety.

## Reproduction

From repository root, host GCC 12.2.0 and standard headers.

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
h=f58862f6e9dad19af039449a0dedff88dcfccb78
src=$c/D02/reviews/runtime-2/client.cpp
mkdir -p "$t/D02/v2" "$t/D01/final"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$c/D01/final/contract.hpp > "$t/D01/final/contract.hpp"
git show "$h:$c/D02/v2/contract.hpp" > "$t/D02/v2/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$t/D02/v2" "$src" -o "$t/client" && "$t/client"
arm-none-eabi-g++ -mcpu=cortex-m0plus -mthumb -Os -std=c++17 -I"$t/D02/v2" -c "$src" -o "$t/p.o"
arm-none-eabi-nm -SC "$t/p.o"
arm-none-eabi-objdump -drC "$t/p.o"
git show "$h:$c/D02/v2/examples.cpp" > "$t/D02/v2/examples.cpp"
(cd "$t/D02/v2" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
```

Both host exits were zero. Client then example printed

```text
key=66 release=1 velocity=97 pedalFrame=31
full=1 prior=51 retained=42
wrapped=123 pending=0
chord 10 merged 16 velocities 0/91 routed 12
burst 48 ordered 51 separate CC 1 final release count 1
Tracks chain 31/0 seed first 1 seed first 0 flip offset 24
Rhythm chain 31/0 seed first 1 seed first 0 flip offset 24
reply OK session 1 -> 2 pending 0 other port 1
```

Repeat pressure, ties and detach on PC/WASM, Pi, mobile and RP2040/RP2350 in V03. Tracks and Rhythm use prepared inclusion decisions and cross the scene boundary at 31/0. Keep repeated and missing flips, sustained B, stale releases and independent Tracks chords for V08. Host execution and object inspection only. Physical timing and concurrency remain unqualified.
