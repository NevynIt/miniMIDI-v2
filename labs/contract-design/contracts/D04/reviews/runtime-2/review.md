# D04 runtime pass 2 — approve

No material issues remain. Both first reviews in v2/handoff.json pin draft 485e0c0fcf4e5dc0ccc188689c5f4d724c990eac. D03 final supplies the nested D02 include using the approved dependency from D03 draft 0b3c2bcbce21f22eaf976d13cffb15686d3ae8d3.

## Independent result

I ran the client before inspecting the example and responses. An unread ready result held capacity. After consuming it and reusing slot zero, start still chose the older queued key 1. I injected an invalid terminal descriptor with four frames and a null pointer. atHit consumed it, returned invalid and cleared the candidate including its group. A duplicate decision returned stale and cleared separate scratch. Queued cancellation required start before fail and poll. The immutable kit then rendered 9000 and 7000 at frames 5 and 6. The cleared replacement cut the remaining tail at frame 7. Storage stayed pinned through stop.

## Runtime decisions

* The layout change saved 16 host bytes and eight Arm bytes for two loads. My M0+ compile assertions confirm a 36-byte pool and 12-byte tickets. Two owner tickets and two echoes bring that subtotal to 84 bytes before candidates, transport and assets. Rebuild consumers together and price other record types separately.
* Arm GCC 12.2.1 -Os emitted submit 58, start 60, poll 58 and atHit 64 bytes in this object, excluding callees. Direct polling removes the successful temporary descriptor assignment. Retain the distinct semantics of poll preserving output on failure and atHit clearing a fresh candidate. Validate wide keys before narrowing. Bind one catalog generation outside playback.
* At N=2 one submit and one start cost at most four slot inspections combined. Finish and consumption use indexed checks. Drain queued work outside playback because N starts can inspect N² slots. Only the owner touches the pool. Reserve dispatch space before launch. The example confirms a refused transfer stays hidden after queue failure until separate D01 retirement. Include synchronized publication and return, IRQ, bus contention, visibility and confirmed quiescence even on cancellation. Bound admission response separately from worker completion and owner service before cutoff. No wait or queue scan per sample.
* The example now resolves one route per block. Dry skips the stateless gain. Wet adds one trim read, one D03 gain entry, 32 scales and 64 output bytes. Each sampler entry processes six events and 32 lane visits. Only the second block packs 64 input bytes into 96 output bytes per profile. Reserve wet cost and a pack every transmitted block. Include dispatch, D02 construction if live, linked helpers, stack and interference in the shared 32-frame budget. Place playback code, data and active clips in internal SRAM. Object sizes establish no deadline.

## Reproduction

From repository root, GCC 12.2.0 host with standard headers.

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
h=412304002da6ad085e61a57fb3d810debc75ef25
src=$c/D04/reviews/runtime-2/client.cpp
for pair in D03:0620a6f305562ab0af654d2689dea2aded1c5a2c D01:1849d20afadfa6b5a44754b4488567036c44d024 D02:29dfd601b3bfb0fe36403539b1da50f6165921b1; do
  d=${pair%:*}/final
  mkdir -p "$t/$d"
  git show "${pair#*:}:$c/$d/contract.hpp" > "$t/$d/contract.hpp"
done
mkdir -p "$t/D04/v2"
git show "$h:$c/D04/v2/contract.hpp" > "$t/D04/v2/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$t/D04/v2" "$src" -o "$t/client" && "$t/client"
arm-none-eabi-g++ -mcpu=cortex-m0plus -mthumb -Os -std=c++17 -I"$t/D04/v2" -c "$src" -o "$t/p.o"
arm-none-eabi-nm -SC "$t/p.o"
git show "$h:$c/D04/v2/examples.cpp" > "$t/D04/v2/examples.cpp"
(cd "$t/D04/v2" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
```

Both host exits were zero. Client then demo printed

```text
pool=56 ticket=16 invalid=1 drained=2
hit=9000 tail=7000 cut=0
Tracks dry 16384 wet 8192 off -4096 absent 0 late 0 busy 1
Rhythm dry 16384 wet 8192 off -4096 absent 0 late 0 busy 1
refused hidden 1 retired 0
queue 56 ticket 16 clip 16 packed 96
```

Replay pressure, failed launches and cutoffs on RP2040/RP2350, Pi, desktop, mobile and WASM. Preserve Tracks and Rhythm distinctions between ready, absent, late and busy through V08 repeated flips and independent sustained voices. Host execution and object inspection only. Physical timing and concurrent transport remain unqualified.
