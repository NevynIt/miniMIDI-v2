# D11 · Five acceptance tests

## 1. Independent extension

A metadata polling service needs no musical ports, MIDI or PB. One synthetic service owner, a shared executable region and an external page use the same public interface as a two-core graph. A 300-cycle turn fits and 301 fails. Restoring the original selection restores replay. This checks offline planning. The consumer owns working applications.

## 2. Remove examples

The isolated header compiles with only these final headers in sibling ID/final directories. From the repository obtain each with git show REVISION:labs/contract-design/contracts/ID/final/contract.hpp. No parser, application, target binary or browser dependency enters compilation.

| ID | Revision |
|---|---|
| D10 | 9f8c4f2eeaf93f0e761728ff3ca1c42e88dbed42 |
| D06 | bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0 |
| D03R | cdcf44caa919773c02e4480f445d1b9b5e8014ed |
| D02 | 29dfd601b3bfb0fe36403539b1da50f6165921b1 |
| D01 | 1849d20afadfa6b5a44754b4488567036c44d024 |

## 3. Coverage

The [matrix](../v1/analysis.md) covers 57 units and 90 capabilities. Each row below is exercised in check.cpp. R234 file identities are real. The surrounding projections, workload changes and evidence handles are synthetic diagnostic inputs. They do not describe the complete linked implementation. In particular 51 events is the D02 window capacity, not Pulse's four-event limit. R270 separately refused five. Negative mutations test the first rejecting pass in isolation. Real edits always require a newly interned selection.

| Edit or condition | Expected and observed |
|---|---|
| Small graph | D10 helper import, one matching connection, one PB and one RR entry at 48 kHz yield replay. Missing helper, incompatible format and shared cross-core owner fail |
| Resource conflict | Move offset 6 to 5. Overlap reports claims 1 and 0. Oversized state fails range |
| MIDI fan-in | 48 + 3 fits. Adding a carried event fails workload |
| Three private owners | One 2048-byte code reservation, three 64-byte state slices. Three 20000-cycle PB jobs fit. One additional cycle fails. Slice separation remains a producer proof |
| CPU overload | 80001 PB plus 20000 protected exceeds 100000. A 52999 PB reserve cannot cover 53000 |
| PSRAM | External claim 4 is valid on the modeled service. A PB reference fails memory |
| Unsupported path | Unsupported emulator verdict prevents a positive grade. Profile and last digest byte changes fail stale |
| Alternate board | Mismatched ISA rejects. Moving to the second target, new SRAM capacity and placement requires matching evidence before replay |
| Readiness | 1 turn + 1 deferral + 1 completion at 32 frames plus 40 delayed frames requires 136. D06 agrees on 136 and 135 |

The user edits board reference, voice allocation, routes and per-core reserves. A successful replay produces a labeled offline candidate and diagnostics only. A separately qualified deployment carries the D10 linked bytes, concrete ranges, context setup, D06 order and readiness gates described in the [guide](README.md). No physical approval, target loader, new UI, emulator, Circuit conversion or inter-node execution is demonstrated.

## 4. Planner uniformity

Every case calls assess with the same records. D10 checks module closure. D06 period arithmetic handles both clock profiles. Per-core sums charge all PB owners, while each RR owner must fit the single turn. Exact evidence matching follows structural checks. Projections are trusted only after external normalization and audit. Repeat parity with concrete D06 bindings, actual media readiness and both Circuit profiles before deployment.

## 5. Unused cost

The checker retains no mutable global state. Empty optional rows need only their host view. With C claims, J jobs, E connections, K cores and L deadlines, assessment adds O(C² + J² + E² + (K + L)J) plus linear table and memory-reference scans and D10 check. Scratch space is constant. The 64-bit period, reservation and lead operations run offline. No checker, diagnostics or evidence table is needed in the target loop.

Arm GNU 12.2.1 relocatable object bytes at -Os, text/data/BSS. The enabled comparison deliberately emits the offline checker on Arm to expose its cost. Omit it from performance builds.

| Target | Include only | Export verify |
|---|---|---|
| M0+ | 0/0/0 | 1678/0/0 |
| M33 | 0/0/0 | 1558/0/0 |

Both enabled objects reference __aeabi_ldivmod and __aeabi_uldivmod. M0+ also references __aeabi_uidivmod. These sizes exclude linked helpers and all caller tables. Host and wasm32 sizes follow. No cycle estimates inferred.

## Reproduce

From D11/v2 set t to an absolute empty scratch directory. Save the C++ fences under the indicated names. Use Bash, GCC 12.2, Arm GNU 12.2.1, Emscripten 3.1.64 and Node 22. Keep assertions enabled.

### check.cpp

```cpp
#include "contract.hpp"
#include <cassert>
#include <cstdio>
using namespace minimidi::planning;
using namespace minimidi::native;
struct TestOwner {
    minimidi::processing::Result step() noexcept { return minimidi::processing::Result::idle; }
};
int main() {
    Target cpu{1,1,1};
    Symbol helper[]{{1,7}};
    Import need[]{{helper[0]}};
    Module modules[]{{cpu,Binding::direct,helper,{}},{cpu,Binding::context,{},need}};
    Resource banks[]{{Kind::exclusive,30},{Kind::sram,8192},{Kind::external,4096}};
    Claim claims[]{{1,0,5,1},{2,0,6,1},{1,1,4096,2048,64},
                    {2,1,6144,192,64},{3,2,0,64,64}};
    Demand loads[]{{2,1,3,3},{2,2,48+3,minimidi::MidiWindow::capacity}};
    Budget cores[]{{150000000,0,30000,12000,8000},{150000000,60000,0,12000,8000}};
    Word shared[]{2,3}, service[]{2,4};
    Job jobs[]{{3,0,Path::turn,23000,service},{2,1,Path::block,53000,shared}};
    Deadline due[]{{0,1,40,136}};
    Connection link[]{{{1,9},{2,9}}};
    Node n{cpu,48000,modules,banks,claims,loads,cores,jobs,due,link};
    Build alpha{{0x5b,0xee,0x3f,0xb5,0x6e,0xd4,0x9f,0xdf,0xe6,0x7e,0xc2,0x9e,0xac,0x17,0x37,0x72,0x67,0x35,0xe8,0xbd,0x32,0xee,0xa2,0x97,0xfb,0x63,0xbc,0x07,0x5f,0xef,0x10,0x09},11}, delta{{0x19,0x01,0xcf,0x07,0xc6,0xe7,0xa6,0xf0,0xb8,0x95,0xe6,0x34,0xe5,0xf2,0x68,0x77,0xf5,0xa2,0x51,0xeb,0xcc,0x3e,0xaa,0x94,0xb2,0xe8,0x78,0x54,0x8f,0xea,0x20,0x47},12};
    Evidence audit{alpha,Grade::replay};
    auto result=[&]{return assess(n,alpha,audit);};
    assert(result().issue==Issue::none && result().grade==Grade::replay);
    TestOwner owner;
    minimidi::timing::Entry turns[]{minimidi::timing::Entry::bind<&TestOwner::step>(owner,23000)};
    minimidi::timing::List rotation(turns);
    assert(rotation.fitsLead(1,40,136) && !rotation.fitsLead(1,40,135));
    // Three owners share claim 2. State is in three slices of claim 3.
    Job trio[]{{4,1,Path::block,20000,shared},{5,1,Path::block,20000,shared},
                {6,1,Path::block,20000,shared}};
    Node three=n;
    three.jobs=trio;
    three.deadlines={};
    Build variant=alpha;
    variant.profile=14;
    assert(assess(three,variant,{variant,Grade::replay}).grade==Grade::replay);
    trio[2].inclusive++;
    assert(assess(three,variant,{variant,Grade::replay}).issue==Issue::block);
    claims[1].offset=5;
    assert(result().issue==Issue::overlap && result().row==1 && result().other==0);
    claims[1].offset=6;
    claims[3].size=UINT32_MAX;
    assert(result().issue==Issue::range);
    claims[3].size=192;
    loads[1].requested++;
    assert(result().issue==Issue::workload);
    loads[1].requested--;
    cores[1].pb=80001;
    assert(result().issue==Issue::period);
    cores[1].pb=52999;
    assert(result().issue==Issue::block);
    cores[1].pb=60000;
    shared[1]=4;
    assert(result().issue==Issue::memory);
    shared[1]=3;
    due[0].leadFrames=135;
    assert(result().issue==Issue::lead);
    due[0].leadFrames=136;
    link[0].source.schema++;
    assert(result().issue==Issue::format);
    link[0].source.schema--;
    n.modules={modules+1,1};
    assert(result().detail==Error::missing);
    n.modules=modules;
    jobs[1].owner=3;
    assert(result().issue==Issue::job);
    jobs[1].owner=2;
    audit.grade=Grade::unsupported;
    assert(result().issue==Issue::unsupported);
    audit.grade=Grade::replay;
    audit.build.profile++;
    assert(result().issue==Issue::stale);
    audit.build=alpha;
    audit.build.image[31]^=1;
    assert(result().issue==Issue::stale);
    n.target.machine=2;
    assert(result().detail==Error::target);
    for(auto& m:modules) m.target=n.target;
    banks[1].size=131072;
    claims[2].offset=0x18000;
    claims[3].offset=0x18800;
    assert(assess(n,delta,audit).issue==Issue::stale);
    audit.build=delta;
    assert(assess(n,delta,audit).grade==Grade::replay);
    // Independent one-turn metadata service, no PB, ports or MIDI.
    Budget b[]{{48000000,0,300,500,200}};
    Job poll[]{{6,0,Path::turn,300,service}};
    Deadline end[]{{0,0,0,64}};
    Node single{n.target,48000,{modules,1},banks,claims,{},b,poll,end,{}};
    Build test{{1},13};
    Evidence synthetic{test,Grade::replay};
    assert(assess(single,test,synthetic).grade==Grade::replay);
    poll[0].inclusive++;
    assert(assess(single,test,synthetic).issue==Issue::turn);
    poll[0].inclusive--;
    assert(assess(single,test,synthetic).issue==Issue::none);
    std::printf("node=%zu job=%zu report=%zu replay only\n",sizeof(Node),sizeof(Job),sizeof(Report));
}
```

### cost.cpp

```cpp
#include "contract.hpp"
#ifdef ENABLE
using namespace minimidi::planning;
Report verify(const Node& n,const Build& b,const Evidence& e) { return assess(n,b,e); }
#endif
```

### Compile and run

```bash
set -e
flags="-std=c++17 -I. -Wall -Wextra -Werror -Os"
echo '#include "contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags -fsanitize=undefined -fno-sanitize-recover=undefined "$t/check.cpp" -o "$t/check"
"$t/check"
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
em++ $flags "$t/check.cpp" -sENVIRONMENT=node -o "$t/check.js"
node "$t/check.js"
for cpu in cortex-m0plus cortex-m33; do
 for mode in '' -DENABLE; do
  arm-none-eabi-g++ $flags -fno-exceptions -fno-rtti -mthumb -mcpu=$cpu $mode -c "$t/cost.cpp" -o "$t/o"
  arm-none-eabi-size "$t/o"
  arm-none-eabi-nm -u "$t/o"
 done
done
```

Expected and observed exit zero with silent include success, object sizes as above and

```text
node=144 job=32 report=20 replay only
node=80 job=24 report=20 replay only
```

### Evidence replay

With the Firmware bundle revisions in ../v1/analysis.md, run the following separately. Expected and observed exit zero for all three suites. R270 reports Alpha and Delta synthetic PASS and strict unqualified. The two hashes below match the probe arrays in order.

```bash
set -e
cd /mnt/data/Firmware
(cd R212 && node check.mjs)
(cd R253 && node test.mjs)
(cd R270 && node test.mjs)
sha256sum R234/out/cortex-m0plus-context-20001000.json R234/out/cortex-m33-context-20018000.json
```

```text
5bee3fb56ed49fdfe67ec29eac1737726735e8bd32eea297fb63bc075fef1009
1901cf07c6e7a6f0b895e634e5f26877f5a251ebcc3eaa94b2e878548fea2047
```

## Independent pass-one replay

1. **Extension.** The tactile cue and second actuator execute on the host. One turn needs 104 frames including one deferral, completion and eight delayed frames. Two need 136. A stale record fails at the new boundary. Matching evidence restores replay.
2. **Isolation.** The consumer builds the five-header dependency closure and D11 alone before staging examples. Its linked kernel uses no planner header.
3. **Coverage.** The compact board first reports pin claims 10 and 9. An explicit move exposes mixer job 2 exceeding the PB budget. The expanded profile fits. Two phases and a mixed PCM block are checked. The MIDI sink accepts 24 attack/release pairs plus three carried events and rejects 25 pairs plus three. External waveform access fails at job 0 claim 11.
4. **Uniformity.** Moving one turn changes another owner's lead from 99 to 131 frames. The runtime probe admits separate 133 and 103 frame bounds at exactly 80000 cycles per core. At 102 frames the second fails on deadline 1, job 3. Maximum deferrals fail safely. Unsupported evidence refuses replay.
5. **Unused cost.** Four host jobs occupy 128 bytes plus referenced tables. No deadlines means no deadline scans. An optional second cue shares the modeled 2048-byte code claim. The fixed host fixture reserves temporary space for both choices. Deployment costs for actual state, service and bindings remain separate.

In D11/v2 with the same absolute scratch directory, Debian GCC 12.2 on x86-64 Linux and access to the pinned Git objects, run the following. Redirect only the planner include and the consumer staging command to the refined header. The fixed kernel digest is toolchain-specific. Investigate any mismatch before accepting evidence.

```bash
set -eu
base=labs/contract-design/contracts/D11
git show 1d367b0d90c5ac15646d9ec0fad4906c5e22bd7c:$base/reviews/planner-1/client.cpp > "$t/original.cpp"
sed 's|D11/v1/contract.hpp|contract.hpp|' "$t/original.cpp" > "$t/planner.cpp"
git show 55d6e2c25de17d32af1e4de001769b2e1cb6b5fc:$base/reviews/runtime-1/client.cpp > "$t/runtime.cpp"
flags="-std=c++17 -I. -O2 -Wall -Wextra -Werror"
for unit in planner runtime; do
  for mode in '' -fsanitize=undefined; do
    c++ $flags $mode "$t/$unit.cpp" -o "$t/$unit"
    UBSAN_OPTIONS=halt_on_error=1 "$t/$unit"
  done
done
mkdir -p "$t/consumer"
for file in examples.cpp kernel.cpp support.hpp CHECKS.md; do
  git show 69de2991c04577bc85de99e6ae880c7987a846ce:$base/consumers/1/$file > "$t/consumer/$file"
done
cp contract.hpp "$t/consumer/"
sed -n '/^set -eu$/,/^`..$/p' "$t/consumer/CHECKS.md" | sed '$d;/^git show .*D11\/v1/c cp contract.hpp "$out/contract.hpp"' > "$t/consumer/run"
repo=$(git rev-parse --absolute-git-dir)
(cd "$t/consumer" && GIT_DIR="$repo" bash run)
```

Expected and observed exit zero. The first two lines each appeared twice, plain and UBSan.

```text
lead=99/131 node=144 job=32 claim=20 report=20
lead row=1 job=3 replay restored; Node=144 Job=32 Deadline=16
362324e9256ebef5b4a0b30790b3bc19cd76b7511e8d57604fcaf069fd216e9f  kernel.so
replay only: voices=2 events=51 lead=104 build=36 report=20
4 exact downloads
```
