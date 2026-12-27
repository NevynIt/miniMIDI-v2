# D10 runtime pass 2 — approve

The revised installation guide resolves the split residence issue. The header matches the draft byte for byte. Keep the dependency proof offline. No new playback entry or scheduler is needed.

## 1. Independent extension — pass

I split a prepared state dependency across two slots. Both images fit their respective pools. Swapping the first into the second pool failed target validation. In a deliberate order violation the reader saw an unprepared provider despite successful staging. Its failed connect triggered exactly one stop. Restaging and activating the provider first worked. Retiring the reader left its provider ready until the final stop. Expected and observed output was `stops=221 provider=0 reader=0`, exit 0.

This probes C hooks against host memory. No payload execution or automated dependency inference is implied.

## 2. Remove examples — pass

Only the four pinned headers below were available on the isolated contract include path. Pool, Image, Instance and Slot suffice for the probe. The guide identifies the owner of the missing information. Neither catalogue checks nor capacity checks establish peer readiness. Keep the ordered rows, hook code, setup and state pinned through the last stop. A locally active slot cannot authorize publication.

## 3. Coverage — pass at contract level

By inspection, P01–18 can share code while preserving independent instance state. P19–20 and L01–08 require verified transitive imports and bounded helper calls. P21–24 and HAL require quiescent device and DMA ownership. E01/E09 control installation and recovery. T01–05 must verify schema, binary, relocation and placement before overwrite. D08 route selection stays at boundaries and unqualified D09 work stays offline.

Replay Tracks sustained polyphony and Rhythm choke and flip transitions on each target, including automation across frame 31/0. Reconcile held notes before retirement. This review tests lifecycle mechanics only. It establishes neither musical parity nor target timing.

## 4. Planner uniformity — pass

Use identical schema, target, binding, footprint and ordering checks for direct and context calls. Address cycles alone need no ordering. Prepare needs earlier prerequisites. Connect can read any prepared local row or an earlier group, independent of connect order. Mutual prepared reads across two slots force co-placement. Refuse before retirement if that cannot fit or peers are unknown. Bind per-instance evidence to the exact plan.

Each successful probe installation reserves two 2048-byte units. Staging copies two bytes total and clears 126, leaving unit slack untouched. Account separately for 64-byte arena cells and stack. Two activations validate two rows, invoke two prepares and one connect. Shutdown adds two reverse stops. The negative attempt invokes one prepare, one connect and one stop. On later group failure the owner must also unwind prior groups in reverse then clear outstanding staged slots. Overwritten bytes require explicit recovery.

Keep writes and visibility barriers outside playback under exclusive ownership across cores, IRQ and DMA. Publish only after all groups succeed. Charge D06 for actual calls, indirect targets, helpers, port resolution and stack with D04R inclusive bounds and verified SRAM closure. No bound follows from row count alone.

## 5. Unused cost — pass

Replaying the pinned first probe against v2 reproduced `retired=321 padding=99 sizes=24/40` (host Slot/Instance bytes). Arm GCC 12.2.1 Cortex-M0+ relocatable text/data/BSS bytes matched pass one. Arithmetic alone used 20/0/0, activation 270/0/12 and exception-free activation 222/0/12. The arithmetic symbol stayed 12 bytes. Start and release were 172 and 38 bytes. Only default activation referenced __gxx_personality_v0. Prefer exception-free compilation where compatible. These objects exclude staging, hook bodies, pinned rows and final link costs. No unused loader state appeared in the arithmetic object.

## Reproduce from repository root

```sh
set -e
t=$(mktemp -d)
c=labs/contract-design/contracts
for pair in D01:1849d20afadfa6b5a44754b4488567036c44d024 D02:29dfd601b3bfb0fe36403539b1da50f6165921b1 D03R:cdcf44caa919773c02e4480f445d1b9b5e8014ed; do
  d=${pair%:*}/final
  mkdir -p "$t/$d"
  git show "${pair#*:}:$c/$d/contract.hpp" > "$t/$d/contract.hpp"
done
mkdir -p "$t/D10/v2"
git show a7d9919d4dbffd84d6c0d59e0f9a08221f76b871:$c/D10/v2/contract.hpp > "$t/D10/v2/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D10/v2"
c++ $flags $c/D10/reviews/runtime-2/client.cpp -o $t/client
$t/client
git show 16221178ee6c47c45104308bb2ed4d810fb7442e:$c/D10/reviews/runtime-1/client.cpp >$t/first.cpp
c++ $flags $t/first.cpp -o $t/first
$t/first
for mode in direct loader no; do
  opt=
  if [ "$mode" != direct ]; then opt=-DLOADER; fi
  if [ "$mode" = no ]; then opt="$opt -fno-exceptions"; fi
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $opt -c $t/first.cpp -o $t/$mode.o
  arm-none-eabi-size $t/$mode.o
  arm-none-eabi-nm -SC $t/$mode.o
done
```
