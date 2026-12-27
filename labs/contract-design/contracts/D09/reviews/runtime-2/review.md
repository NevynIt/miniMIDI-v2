# D09 runtime pass 2 — approve

Approve the optional task boundary. Stock Lua remains offline. I traced 88 predecessor commits. The refined header matches draft 6b5562dc668f1c1e05f168b892adfef2ac729f5a byte for byte. The guide now correctly charges frozen slots against other services' lead.

## 1. Independent extension — pass

A synthetic continuation and independent service share a real D06 rotation. A reserve equal to the full 100-cycle grant failed. A reserve of 20 left 80 for the provider. In a synthetic 1000-cycle period with 150 protected cycles, lag 751 deferred the first slot and lag 750 dispatched it. The provider returned ready once. After freeze the peer ran, the frozen slot returned idle without resuming, then the peer ran again. After scheduled references retired, take transferred the provider exactly once. Constant timer readings isolate dispatch decisions. They measure no execution latency.

## 2. Remove the examples — pass

Only D09, D04R and the D06/D03R/D02/D01 chain were present. The header supplies the phase and lifecycle checks. D06 supplies scheduling. The probe provides only a timer, provider and peer. No Lua SDK or application support was needed.

## 3. Coverage — pass within scope

Executed deferral, dispatch, freeze and teardown. My replayed first probe also covers waiting, wake, offline fallback, wide cutoff and illegal provider return. By inspection of the pinned analysis, responses and acceptance evidence

* I11 owns private execution. I06/I09 and L01–04 consume copied actions at owner boundaries. D04R and D05 work must progress independently. Correlate replies before wake and keep D08 applied state authoritative. Never suspend with borrowed windows, device locks or indispensable shared state.
* P01–24 playback and mandatory service remain independent. P19–20 imports need bounded closure. No general module preemption follows. Preserve Tracks and Rhythm scene cuts, frame 31/32 ordering, seeded choices, automation, flips, choke and independent sustained voices. Never backdate a late cue.
* The draft's Lua loop, GC, string and native-binding evidence is offline. I did not rerun the interpreter fixture. R261 instruction hooks cannot bound a single long operation. A restricted interpreter needs bounded indivisible work. Native interruption needs a private C stack, architectural context, allocator isolation and measured worst masked and nested IRQ delays. Keep actual suspension qualification in V06.

## 4. Planner uniformity — pass

The same D06 entry and lead rules cover both owners. With no deferrals or transport delay, 64 frames passed for the peer alone and failed with the task included. Freezing preserves the scheduled slot. Remove it only by stopped replanning. Match the D04R build and full inclusive cost to the RR entry. Include dispatch, timing, worst expiry delay, save, return and publication once. Check linked SRAM closure, stack, heap and bus interference. Reject missing evidence. Freeze a returning overrun before redispatch. Nonreturn needs independent supervision and safe fallback.

## 5. Unused cost — pass

Rebuilt my original isolated fixture with Arm GCC 12.2.1 Cortex-M0+ -Os. Byte counts matched pass one.

| Configuration | text | data | BSS | direct body |
|---|---:|---:|---:|---:|
| Synthetic provider only | 20 | 8 | 0 | 12 |
| Add global Task and drive | 120 | 12 | 12 | 12 |

The enabled object includes a 60-byte drive and 24-byte startup initializer. Account for construction once and the provider separately. An omitted workspace needs no VM allocation or RR entry. A frozen dispatch still incurs scheduling, clock reads and the idle check. No code-size measurement establishes an expiry bound.

## Local reproduction

From repository root, GCC 12.2.0 host. Expected and observed zero exits and these lines in order

```text
idle=1 resumes=1 peer=2
limit=69500 offline=0 detached=1 task=16
```

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D09/reviews/runtime-2/client.cpp
for pair in D01:1849d20afadfa6b5a44754b4488567036c44d024 D02:29dfd601b3bfb0fe36403539b1da50f6165921b1 D03R:cdcf44caa919773c02e4480f445d1b9b5e8014ed D04R:921ae0ce9ee519f2e130042d43241aa90c8d2fc8 D06:bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0; do
  d=${pair%:*}/final
  mkdir -p "$t/$d"
  git show "${pair#*:}:$c/$d/contract.hpp" > "$t/$d/contract.hpp"
done
mkdir -p "$t/D09/v2"
git show 59c9ca19f1e3f182049b8348ccb2602bc49b82b3:$c/D09/v2/contract.hpp > "$t/D09/v2/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D09/v2"
c++ $flags "$src" -o "$t/client" && "$t/client"
git show 0c40b6611fb67e357ba8a0a40968d609f1728cea:$c/D09/reviews/runtime-1/client.cpp > "$t/first.cpp"
c++ $flags "$t/first.cpp" -o "$t/first" && "$t/first"
for mode in direct enabled; do
  opt=
  if [ "$mode" = enabled ]; then opt=-DENABLE; fi
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $opt -c "$t/first.cpp" -o "$t/$mode.o"
  arm-none-eabi-size "$t/$mode.o"
  arm-none-eabi-nm -SC "$t/$mode.o"
done
```

Repeat rotation, wait, teardown and playback with scripting omitted on PC/WASM, Pi, mobile and RP2040/RP2350. Hardware timing and actual native suspension remain unqualified.
