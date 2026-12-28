# D09 runtime pass 1 — approve

Approve the optional continuation boundary. **Stock Lua remains offline.** The header controls admission and return states. It cannot interrupt a provider or prove its return bound. I followed 84 predecessor commits from the draft handoff.

## 1. Independent extension — pass

A minimal provider records the supplied allowance and reports a simulated suspension. Wrong profile and a reserve equal to the full budget failed. The unarmed turn remained idle. A synthetic 70000-cycle grant with 500 reserved delivered 69500 intact. Armed offline access failed. Waiting suppressed dispatch and blocked take. Freezing retained the wait. Premature rearming failed, one correlated wake succeeded and duplicate wake failed. The frozen RR path stayed idle. A stopped offline call passed zero and completed. Take transferred the provider once. A second provider returning the illegal running state faulted once, then stayed idle through cleanup.

## 2. Remove the examples — pass

Only D09, D04R and the D06/D03R/D02/D01 chain were needed. The header defines the exact nonthrowing provider signature, ownership and transition rules without a Lua SDK. D05 and D08 apply at integration. The probe simulates only provider returns. No VM, scheduler or application behavior was added.

## 3. Coverage — pass within scope

Executed the transitions above. By inspection of v1 analysis and acceptance, the draft separately exercises a Lua 5.4.8 loop, native string and collection work and queued edits. I did not rerun that interpreter fixture.

* I11 owns the private workspace. I06/I09 and L01–04 compose copied actions with D08 applied state. D04R and D05 owners must progress independently, correlate replies and install private copies before wake. Do not retain block views or device locks across a yield.
* P01–24 playback and mandatory service remain independent. P19–20 native imports need bounded closure. No general preemption follows. Tracks and Rhythm retain prepared probability, frame 31/32 ordering, flips, choke, automation and independent sustained voices. Keep the prior selection until its owner cut. Never replay a late cue.
* R261 count hooks support offline progress checks. One opcode, GC, allocation or native call can exceed an instruction budget in elapsed time. A constrained interpreter must bound each indivisible step. Timer suspension requires private VM and C stack, full register context, bounded masked intervals, IRQ nesting and safe allocator reentry. Test those separately in V06.

## 4. Planner uniformity — pass

Both provider types use the same service-only D04R rule. The second provider's zero evidence failed admission. Match profile and exact D06 entry cost, then reserve dispatch, timer uncertainty, worst expiry delay, save, return and publication once. Validate linked helpers, stack, heap, SRAM placement, bus and IRQ interference. An arithmetic fit alone never qualifies live dispatch. Omit an unproven entry. Freeze after a returning overrun. A stuck call needs an independent supervisor and safe output fallback. Quiesce workers, callbacks and scheduled references before reclamation. Close and finalizers belong offline.

## 5. Unused cost — pass

Arm GCC 12.2.1 Cortex-M0+ -Os objects exclude main. Both retain the same synthetic provider and direct call to isolate wrapper overhead.

| Build | text | data | BSS | direct body |
|---|---:|---:|---:|---:|
| Provider alone | 20 | 8 | 0 | 12 |
| Add global Task and drive | 120 | 12 | 12 | 12 |

Bytes from size and nm. The enabled object contains a 60-byte drive and 24-byte startup initializer. No provider call instruction remained in this inlined stub. A real binding must charge its actual closure. Budget the global initializer or construct during stopped setup. A frozen scheduled task still costs D06 dispatch, timing reads and an idle check. Remove its entry at stopped replanning when no service is needed. A fully omitted workspace needs neither task nor VM resources. No timing inference from these objects.

## Local reproduction

From repository root, GCC 12.2.0 host. Expected and observed exit zero with

```text
limit=69500 offline=0 detached=1 task=16
```

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D09/reviews/runtime-1/client.cpp
for pair in D01:1849d20afadfa6b5a44754b4488567036c44d024 D02:29dfd601b3bfb0fe36403539b1da50f6165921b1 D03R:cdcf44caa919773c02e4480f445d1b9b5e8014ed D04R:921ae0ce9ee519f2e130042d43241aa90c8d2fc8 D06:bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0; do
  d=${pair%:*}/final
  mkdir -p "$t/$d"
  git show "${pair#*:}:$c/$d/contract.hpp" > "$t/$d/contract.hpp"
done
mkdir -p "$t/D09/v1"
git show 6b5562dc668f1c1e05f168b892adfef2ac729f5a:$c/D09/v1/contract.hpp > "$t/D09/v1/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D09/v1"
c++ $flags "$src" -o "$t/client" && "$t/client"
for mode in direct enabled; do
  opt=
  if [ "$mode" = enabled ]; then opt=-DENABLE; fi
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $opt -c "$src" -o "$t/$mode.o"
  arm-none-eabi-size "$t/$mode.o"
  arm-none-eabi-nm -SC "$t/$mode.o"
done
arm-none-eabi-objdump -dC "$t/enabled.o"
```

Repeat wait, recovery, teardown and playback with scripting omitted on PC/WASM, Pi, mobile and RP2040/RP2350. Hardware timing and actual native suspension remain unqualified.
