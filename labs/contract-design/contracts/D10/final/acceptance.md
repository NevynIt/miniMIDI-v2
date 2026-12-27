# D10 · Acceptance evidence

## 1. Independent extension

A stopped diagnostic counter bank binds one existing processing::Process signature to three contexts. The first state advances 4 → 6 → 9 across two different borrowed views. Peers remain at 4. A failed third preparation retires two successes. A later connection failure retires all three. After a successful retry active overwrite fails, stop retires three more, and a library-only image replaces the old one. Total eight stop calls. These are public-interface conformance probes. No application or executable byte interpretation is embedded in the header.

## 2. Remove the examples

Compile only contract.hpp and the D03R chain. Keep paths under labs/contract-design/contracts with each dependency in its final folder. Retrieve each contract.hpp via git show REVISION:labs/contract-design/contracts/ID/final/contract.hpp. The include-only check succeeded without any consumer source.

| ID | Revision |
|---|---|
| D03R | cdcf44caa919773c02e4480f445d1b9b5e8014ed |
| D02 | 29dfd601b3bfb0fe36403539b1da50f6165921b1 |
| D01 | 1849d20afadfa6b5a44754b4488567036c44d024 |

## 3. Coverage

See [inventory and evidence](../v1/analysis.md). The following separates executable checks from required consumer work.

| Worked case | Draft check and remaining evidence |
|---|---|
| Native synth and helper at two addresses | Re-linked the existing R267 mixed kernel and helper at both bases for both CPUs. All four text images matched golden bytes. R213/R234 supply the instrument precedent. Consumer still supplies the musical synth and audible comparison |
| Shared code, three contexts | Single compiled entry, three private states. Consumer checks voice independence, shared tables and output. V tests measure actual memory and dispatch |
| Live route view | Two consecutive C calls see different values without changing staged bytes. Consumer must apply the actual route at a coherent block cut and check old and new destinations |
| Wrong target or missing dependency | Machine, convention, plan, base, absent provider, duplicate name, schema mismatch and init cycle refused. Link cycle succeeds. Wrapped range, short pool and short residence refused |
| Stopped swap | Active staging denied, failed hooks unwind, replacement succeeds after stop. No simultaneous readers simulated. Hardware quiescence, cache handling, device retirement and actual machine-code activation remain open |

## 4. Planner uniformity

The same catalogue check accepts a direct and context module with mutual references. Only one dependency is required during local setup. Adding the reverse init edge fails order. Both a 2048-byte initialized residence and a 4096-byte library use the same stage and activation path. Owner preflight must still verify binding selection, IDs, physical map, closure and workload evidence before handing off any addresses. D04R and D06 retain their own admission rules. No provider switch or live graph search. For M modules, E exports and I imports the simple offline scans take O(M + E(M+E) + I(M+E)) and constant extra space.

## 5. Unused cost

Omit the slot for resident fixed builds. Arm GNU 12.2.1 relocatable objects with -Os, bytes from size, no undefined symbols from nm. Enabled includes one global slot and public stage, activate and stop wrappers.

| Target | Omitted text/data/BSS | Enabled text/data/BSS |
|---|---|---|
| Cortex-M0+ | 0/0/0 | 478/0/12 |
| Cortex-M33 | 0/0/0 | 454/0/12 |

One RAM write per resident byte, one validation pass over instances and at most one prepare and connect per row. Stop is reverse linear. No added per-sample or per-block dispatch. Metadata, payload, aligned state, adapters, stack, helpers, linked padding and code visibility costs are separate. Host pointers double the measured slot and row sizes versus wasm32. These observations imply no MCU cycle guarantee.

## Reproduce

From D10/v2 set t to an absolute empty scratch directory. Save each C++ fence there with its indicated filename. Use Bash, GCC 12.2, Emscripten 3.1.64, Node and the Arm tools above. Keep assertions enabled.

### check.cpp

```cpp
#include "contract.hpp"
#include <cassert>
#include <cstdio>
using namespace minimidi::native;
constexpr Target cpu{1,2,1};
constexpr Symbol a[]{{1,8}}, b[]{{2,9}};
constexpr Import needsA[]{{a[0],true}}, needsB[]{{b[0]}};
constexpr Module pair[]{{cpu,Binding::direct,a,needsB},{cpu,Binding::context,b,needsA}};
static_assert(check(cpu,pair)==Error::ok);
static_assert(units(2049)==2 && cells(65)==2 && units(UINT32_MAX)==2097152);
struct State { Word n; };
static Word stops,fail;
extern "C" Word init(void* s,const void* p) {
    if (!p) return 2;
    static_cast<State*>(s)->n=*static_cast<const Word*>(p);
    return 0;
}
extern "C" Word join(void*) { return fail; }
extern "C" void endState(void*) { ++stops; }
extern "C" Word visit(void* s,std::uint64_t,const void* view) {
    static_cast<State*>(s)->n+=*static_cast<const Word*>(view);
    return 0;
}
int main() {
    Module m[]{pair[0],pair[1]};
    assert(check(cpu,{m,1})==Error::missing);
    assert(check({1,3,1},m)==Error::target);
    Import cycle[]{{b[0],true}};
    m[0].imports=cycle;
    assert(check(cpu,m)==Error::order);
    m[0]=pair[0];
    m[1].exports=a;
    assert(check(cpu,m)==Error::duplicate);
    Symbol wrong[]{{2,10}};
    m[1].exports=wrong;
    assert(check(cpu,m)==Error::schema);
    Byte mem[4096]{}, payload[]{7,3};
    Slot slot;
    Pool pool{cpu,41,0x20001000,2048,mem};
    Image x{cpu,41,pool.base,2049,payload};
    assert(slot.stage(pool,x)==Error::space && !mem[0]);
    x.resident=2048;
    auto bad=x;
    bad.target.machine=9;
    assert(slot.stage(pool,bad)==Error::target);
    bad=x;
    bad.resident=1;
    assert(slot.stage(pool,bad)==Error::malformed);
    bad=x;
    auto high=pool;
    high.base=bad.base=0xffffffc0;
    assert(slot.stage(high,bad)==Error::space && !mem[0]);
    assert(slot.activate({})==Error::order);
    ++x.plan;
    assert(slot.stage(pool,x)==Error::target);
    --x.plan;
    mem[2047]=9;
    assert(slot.stage(pool,x)==Error::ok && mem[0]==7 && !mem[2047]);
    State counters[3]{};
    Instance rows[3]{};
    Word start=4,first=2,next=3;
    for (unsigned i=0;i<3;++i) rows[i]={&counters[i],&start,init,endState,join};
    rows[2].setup=nullptr;
    assert(slot.activate(rows)==Error::init && stops==2 && !slot.active());
    rows[2].setup=&start;
    fail=1;
    assert(slot.stage(pool,x)==Error::ok);
    assert(slot.activate(rows)==Error::connect && stops==5 && !slot.active());
    fail=0;
    assert(slot.stage(pool,x)==Error::ok && slot.activate(rows)==Error::ok);
    minimidi::processing::Process* pb=visit;
    assert(slot.active() && slot.stage(pool,x)==Error::busy);
    assert(!pb(rows[0].state,0,&first) && !pb(rows[0].state,1,&next));
    assert(counters[0].n==9 && counters[1].n==4 && counters[2].n==4 && mem[0]==7);
    slot.stop();
    pool.base=0x20018000;
    assert(slot.stage(pool,x)==Error::target);
    Byte other[]{8};
    pool.plan=42;
    Image y{cpu,42,pool.base,4096,other};
    pool.bytes=4096;
    assert(slot.stage(pool,y)==Error::ok && slot.activate({})==Error::ok);
    slot.stop();
    assert(stops==8 && mem[0]==8);
    std::printf("slot=%zu instance=%zu stops=%u\n",sizeof(slot),sizeof(Instance),unsigned(stops));
}
```

### cost.cpp

```cpp
#include "contract.hpp"
#ifdef ENABLE
using namespace minimidi::native;
Slot slot;
Error load(Pool p,const Image& x) { return slot.stage(p,x); }
Error start(Rows<Instance> r) { return slot.activate(r); }
void retire() { slot.stop(); }
#endif
```

### Compile and execute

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

### Independent offline link comparison

Use the pinned R267 bundle from ../v1/analysis.md. Only temporary outputs are written.

```bash
set -e
for cpu in cortex-m0plus cortex-m33; do
  prefix=/mnt/data/Firmware/R267/out/$cpu
  arm-none-eabi-readelf -Wr "$prefix-mixed.o" | grep R_ARM_THM_CALL
  for base in 20001000 20018000; do
    arm-none-eabi-ld -Ttext=0x$base -e mix_pb267 "$prefix-mixed.o" "$prefix-scale.o" -o "$t/link.elf"
    arm-none-eabi-objcopy -O binary -j .text "$t/link.elf" "$t/link.bin"
    cmp "$t/link.bin" "$prefix-$base.bin"
    arm-none-eabi-nm "$t/link.elf" | grep ' T scale267'
  done
done
```

Expected and observed exit zero throughout. Host printed `slot=24 instance=40 stops=8` and Node printed `slot=12 instance=20 stops=8`. Size results are above. R_ARM_THM_CALL appeared at 0x64 on M0+ and 0x5e on M33. nm reported scale267 at 20001094 and 20018094 on M0+, 20001088 and 20018088 on M33 (hex). All cmp calls succeeded. The placement check compares existing Arm objects separately from the portable lifecycle probe. No hardware run.

## Refinement replay · first-pass clients

1. **Independent extension.** Two peer hooks each read the other's prepared flag. Deliberately bypassing preflight, both split orders return connect even after both images stage. The first slot unwinds and neither peer is ready. A single activation over both rows succeeds and reverse stop clears both. The independent consumer swaps a running synth for a polarity counter only after stop, rejects a bad setup and recovers. The counter preserves sign across silence and block boundaries.
2. **Remove examples.** The header remains byte-identical to draft b350d55a2446a46ff994912aef7ccf63e755eaa6. Only the planner include path and the consumer staging command change for replay. No helper is needed by the API.
3. **Coverage.** Both x86-64 direct calls reached the intended helper. Three contexts produced matching samples across rotated output views. The runtime probe observed reverse cleanup 321 even for a row that had yet to connect, and retained byte 65 outside the residence. No execution from the scratch image, physical cache test or Circuit file replay.
4. **Planner uniformity.** For mutual connect dependencies the proposed group numbers must satisfy both A ≤ B and B ≤ A. Only equal numbers pass. A prepare edge needs strict precedence by group then row. Pure address references impose neither rule. These are offline checks by inspection. The probe exercises the consequences of ignoring them and the successful grouped layout. A 2049-byte group failed at 4095 bytes and succeeded at 4096.
5. **Unused cost.** Two slots plus two rows used 128 host bytes versus 104 grouped, excluding states. Both reserve two units. No new fields or runtime checks. With group and row indices, verification scans the declared dependencies once. The smaller runtime probe excludes stage and shows why build flags matter.

Run from D10/v2 with the same absolute scratch directory, Bash, GCC and Git history. Expected and observed exit zero on x86-64 Linux.

```bash
set -eu
base=labs/contract-design/contracts/D10
git show 90e1342458e1ef019201b4dce14a566a7962bd92:$base/reviews/planner-1/client.cpp > "$t/original.cpp"
sed 's|D10/v1/contract.hpp|contract.hpp|' "$t/original.cpp" > "$t/planner.cpp"
git show 16221178ee6c47c45104308bb2ed4d810fb7442e:$base/reviews/runtime-1/client.cpp > "$t/runtime.cpp"
flags="-std=c++17 -I. -O2 -Wall -Wextra -Werror"
for unit in planner runtime; do
  for mode in '' -fsanitize=undefined; do
    c++ $flags $mode "$t/$unit.cpp" -o "$t/$unit"
    UBSAN_OPTIONS=halt_on_error=1 "$t/$unit"
  done
done
mkdir -p "$t/consumer"
for file in examples.cpp helper.cpp support.hpp CHECKS.md; do
  git show a80fb0eb54729490c64b541b6b47a0d5c92d0535:$base/consumers/1/$file > "$t/consumer/$file"
done
cp contract.hpp "$t/consumer/"
sed -n '/^set -eu$/,/^PY$/p' "$t/consumer/CHECKS.md" | sed '/^git show .*D10\/v1/c cp contract.hpp "$out/contract.hpp"' > "$t/consumer/run"
(export GIT_DIR=$(git rev-parse --absolute-git-dir); cd "$t/consumer" && bash run)
for mode in '' '-DLOADER' '-DLOADER -fno-exceptions'; do
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $mode -c "$t/runtime.cpp" -o "$t/runtime.o"
  arm-none-eabi-size "$t/runtime.o"
  arm-none-eabi-nm -u "$t/runtime.o"
done
```

Both plain and UBSan reviewer runs printed

```text
split=connect,connect joined=ok slot=24 row=40 state=16
retired=321 padding=99 sizes=24/40
```

Both consumer links printed `ok hash=2608062464 crossings=2 job=16 meter=16 slot=24`. objdump confirmed 600107 → 600000 and 700107 → 700000 in hex. The pulse and meter prefixes measured 310 and 214 bytes respectively. Four exact local consumer downloads passed. The M0+ arithmetic-only, activation and exception-free activation objects measured 20/270/222 bytes text and 0/12/12 BSS with zero data. Only default activation referenced __gxx_personality_v0.
