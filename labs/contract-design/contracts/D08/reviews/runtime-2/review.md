# D08 runtime pass 2 — approve

No material issues remain. I traced 79 predecessor commits. The initial reviews pin 9037ead3e9da99be6885be241258c52532b407ff. The refinement documents one reducer per domain and replaces the function address comparison with a type check. It leaves FIFO transitions and layout unchanged.

## 1. Independent extension — pass

Two peers backed by different D02 stream types submitted relative changes against revision zero. The queued changes stayed hidden. The first applied 4. The second returned stale with source 8. Explicitly resubmitting against the observed revision applied 10. A captured target survived a refused release and retried at 4. The idle receipt retained revision 2. Both endpoints detached after cleanup. This ran under optimized GCC with nonrecovering UBSan. A null reducer failed compilation under UBSan with the intended diagnostic.

## 2. Remove the examples — pass

The isolated tree contained D08, D02 and D01 headers only. No UI, scheduler or support library was needed. The single-reducer rule is now visible at step. Bind that choice consistently for the domain. The type check rejects null without storing a reducer in each request.

## 3. Coverage — pass within scope

Executed competing sessions, rebase and release retry. Replayed my pinned first probe for rollback, busy retry, duplicate rejection and reconnect. Remaining mapping by inspection of v1 analysis and v2 responses

* I01–03, I05, I07 and I09 compose normalized input and independent held targets. Reserve release capacity before attacks. P01–07 and L01–04 own ordered boundary effects. A cable change sends no chase. Release follows the current patch. Jump tests landing only. Keep Panic independent of FIFO capacity and require explicit Resume.
* I04/I08 project confirmed state through MIDI or pixels. I06 must pair a coherent snapshot with the right revision. I10 and L05–08 pin generation lifetimes. I11 scripts stay off deadline-critical paths. E01 retires startup storage once after quiescence. Headless plans omit display work.
* Tracks and Rhythm need captured part, step and automation identity across scene changes. Repeat frame 31/0, stale feedback, choke, independent chords and delayed releases in V08.

## 4. Planner uniformity — pass

The same FIFO and receipt rules worked for MIDI and byte endpoints with distinct source IDs. The first probe also exercises a joint two-field candidate. Bind units, owner, writer order and maximum reducer and equality work offline. Reject a next-cut guarantee for two queued edits with only one guaranteed step. Deduct existing backlog from both slots and guaranteed service. Stale and offline entries consume turns too. Reserve response and cleanup capacity separately. Serialize mutation and snapshots, synchronize external delivery and retire device views before detach.

## 5. Unused cost — pass

The first probe rebuilt against v2 with Arm GCC 12.2.1 Cortex-M0+ -Os reproduced these pass-one object sizes in bytes.

| Build | text | data | BSS | local setter |
|---|---:|---:|---:|---:|
| Direct | 32 | 2 | 0 | 24 |
| Add domain and step | 332 | 6 | 68 | 24 |

The local path still avoids session and revision work. The shared object emits a 212-byte apply body with an indirect liveness check, direct call to the 32-byte reducer and memset on the idle path. Budget the linked helper in SRAM. End a bounded drain on idle. Add startup, peers, submission, replies, candidate copies, equality, stack, IRQ and feedback service separately. No cycle bound follows from these sizes.

## Local reproduction

From repository root, GCC 12.2.0 host. Expected and observed zero exits and these lines in order

```text
applied=10 released=4 revision=2
pair=3/-4 revision=1 sizes=2/24/80
```

The negative compile failed as expected with “step requires a non-null reducer”.

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D08/reviews/runtime-2/client.cpp
mkdir -p "$t/D01/final" "$t/D02/final" "$t/D08/v2"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$c/D01/final/contract.hpp > "$t/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$c/D02/final/contract.hpp > "$t/D02/final/contract.hpp"
git show 2cbc01a0872cbb756144ddc8b7665a0d90189513:$c/D08/v2/contract.hpp > "$t/D08/v2/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D08/v2"
c++ $flags -O2 -fsanitize=undefined -fno-sanitize-recover=all "$src" -o "$t/client" && "$t/client"
! c++ $flags -O2 -fsanitize=undefined -DREJECT -c "$src" -o "$t/no.o"
git show f912e52a3015f32d3006f6632fce44f0c0324c82:$c/D08/reviews/runtime-1/client.cpp > "$t/first.cpp"
c++ $flags -DSHARED "$t/first.cpp" -o "$t/first" && "$t/first"
for mode in direct shared; do
  opt=
  if [ "$mode" = shared ]; then opt=-DSHARED; fi
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $opt -c "$t/first.cpp" -o "$t/$mode.o"
  arm-none-eabi-size "$t/$mode.o"
  arm-none-eabi-nm -SC "$t/$mode.o"
done
arm-none-eabi-objdump -drC "$t/shared.o"
```

Repeat pressure, disconnect and release checks on PC/WASM, Pi, mobile and RP2040/RP2350. Hardware timing and concurrent execution remain unqualified.
