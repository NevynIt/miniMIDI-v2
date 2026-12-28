# D08 runtime pass 1 — approve

No material API gap found. I followed 75 predecessor commits. D02 and its D01 include are the only code dependencies of this probe.

## 1. Independent extension — pass

A signed pair uses a private candidate and one revision. The first request wrote the first field but failed validation of the second. The authoritative first field stayed at −8. A full two-entry FIFO refused sequence 3, then accepted the same sequence after one step freed space. Applying sequence 2 made that retry stale. Resubmitting its consumed sequence returned duplicate. After detach and reattach, a queued old-generation edit returned offline with its original identity. New sequence 1 returned unchanged. Only the successful joint edit advanced revision. The direct tagged register also rejected 9 without changing −8.

## 2. Remove the examples — pass

An isolated build used the pinned header, D02, D01 and standard headers. No transport, UI or scheduler was needed. Keep one Peer per endpoint and conflict domain through retirement, one reducer per domain and one serialized owner. The README supplies these conventions. Minor suggestion: repeat the one-reducer rule beside step. Selecting a different template argument per call would reinterpret queued intents. A comment costs no dispatch or storage.

## 3. Coverage — pass within scope

Executed local and competing revision paths with two generations of one endpoint. Remaining mapping by inspection of v1 analysis and README

* I01–03, I05, I07 and I09 compose normalized input, direct values or edits and Held per independent gesture. Reserve releases before presses. Failed release must preserve the target and deliver nothing. Reconcile held actions before disconnect. A captured source action still follows current routing.
* I04/I08 project confirmed state to D05 pixels or D02 lamps. I06 retains private navigation and pairs receipts with coherent snapshots. I10/L05–08 pin prepared generations through last use. I11 scripts submit intents outside hard deadlines. Headless owners omit feedback storage.
* E01 uses Startup once per boot. Quiesce devices and end views before take. No recapture. P01–07 and L01–04 own ordered boundary effects. Cable edits generate no chase. Jump tests landing only. Reserve Panic independently of edit pressure and require explicit Resume.
* Tracks and Rhythm retain the original part, pattern, step and automation target across scene changes. Replay held edits, release after remapping, independent Tracks chords, stale feedback and missing flips in V08. These are integration obligations beyond the probe.

## 4. Planner uniformity — pass

Bind type, domain, owner, writer order, service capacity and output space before activation. A local register needs no queue. The pair needs one indivisible publication. With two queued requests and one guaranteed step per boundary, reject a next-boundary promise for both. Reserve two steps or allow two serviced boundaries plus transport and scheduling delay. Busy permits retry only before a newer acceptance. A lost receipt needs resynchronization. Never run device effects inside the reducer. Snapshot read and revision together before mutation. Cross-core feedback needs synchronized handoff and confirmed hardware retirement.

## 5. Unused cost — pass

Arm GCC 12.2.1 Cortex-M0+ -Os objects exclude main and printing.

| Configuration | text | data | BSS | setLocal body |
|---|---:|---:|---:|---:|
| Tagged register | 32 | 2 | 0 | 24 |
| Add domain and step | 332 | 6 | 68 | 24 |

The local path carries no queue, revision or session lookup. The enabled object contains a 68-byte domain and a 32-byte startup initializer. Add actual peers, endpoints, submission code, receipt space and stack separately. Host sizes were 2, 24 and 80 bytes for register, peer and domain.

The 212-byte apply body has an indirect session check and a direct call to the 32-byte reducer. Each submit also checks liveness. No FIFO scan. Budget an intent copy, four-byte candidate, equality and conditional four-byte commit. **Minor timing detail.** Even the empty step calls memset for a 20-byte receipt in this object. Charge the linked helper and SRAM placement. Stop a bounded drain on idle to avoid repeated empty calls. Keep initialization outside playback. Include D06 interference, IRQ and feedback service separately. Object sizes establish no deadline.

## Local reproduction

From repository root, GCC 12.2.0 host. Expected and observed exit zero with

```text
pair=3/-4 revision=1 sizes=2/24/80
```

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D08/reviews/runtime-1/client.cpp
mkdir -p "$t/D01/final" "$t/D02/final" "$t/D08/v1"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$c/D01/final/contract.hpp > "$t/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$c/D02/final/contract.hpp > "$t/D02/final/contract.hpp"
git show 9037ead3e9da99be6885be241258c52532b407ff:$c/D08/v1/contract.hpp > "$t/D08/v1/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D08/v1"
c++ $flags -DSHARED "$src" -o "$t/client" && "$t/client"
for mode in direct shared; do
  opt=
  if [ "$mode" = shared ]; then opt=-DSHARED; fi
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $opt -c "$src" -o "$t/$mode.o"
  arm-none-eabi-size "$t/$mode.o"
  arm-none-eabi-nm -SC "$t/$mode.o"
done
arm-none-eabi-objdump -drC "$t/shared.o"
```

Repeat rollback, pressure, disconnect and applied feedback checks on PC/WASM, Pi, mobile and RP2040/RP2350. No hardware timing or concurrent execution qualification.
