# Revision 2 conformance

## 1. Independent extension

A cumulative reservation fence consumes a bounded request per block. An independent drain consumes one credit per RR turn. The probe wires separate cells, rejects an absent binding, overruns a budget, checks shutdown and starts cleanly. Save this diagnostic as check.cpp in a scratch directory. From this stage directory set t to that directory. Only the pinned D02 and transitive D01 headers are needed.

```cpp
#include "contract.hpp"
using namespace minimidi;
using namespace minimidi::processing;
struct Fence {
    struct Setup { Count* limit; };
    struct Ports { Count request; };
    static constexpr Work work{0,0,0,0,0,Entries::pb};
    static bool valid(Setup s) { return s.limit; }
    Count total=0;
    Result process(Setup s,Block,Ports p) {
        if (total>*s.limit || p.request>*s.limit-total) return Result::fault;
        total+=p.request;
        return Result::ok;
    }
};
struct Drain {
    using Setup=Fence::Setup;
    static constexpr Work work{0,0,0,0,0,Entries::rr};
    static bool valid(Setup s) { return s.limit; }
    Result step(Setup s) {
        if (!*s.limit) return Result::idle;
        --*s.limit;
        return Result::ok;
    }
};
using F=Job<Fence>;
using D=Job<Drain>;
MINIMIDI_JOB_V1(fence,F,pb)
MINIMIDI_JOB_V1(drain,D,rr)
template<class J>
constexpr bool fits(unsigned bytes,bool rr) {
    return J::work.rate==48000 && sizeof(J)<=bytes &&
           (rr || J::work.entries==Entries::pb);
}
static_assert(fits<F>(32,true) && fits<D>(32,true));
static_assert(!fits<D>(32,false) && !fits<F>(1,true));
F f;
#ifdef BANK
Voices<3> bank;
extern "C" bool replace(Count i) { return bank.start(i); }
#endif
#ifndef OBJECT
#include <cassert>
#include <cstdio>
int main() {
    Count a=4,b=1;
    D d;
    D::Setup s{&b};
    assert(f.prepare({nullptr})==Result::invalid);
    assert(f.prepare({&a})==Result::ok && f.pb(1,{3})==Result::ok);
    assert(f.pb(2,{2})==Result::fault && f.pb(3,{1})==Result::stopped);
    f.stop();
    assert(f.prepare({&a})==Result::ok && f.pb(4,{4})==Result::ok);
    f.stop();
    assert(!drain_prepare(&d,&s) && !drain_rr(&d) && b==0);
    assert(drain_rr(&d)==1 && drain_rr(nullptr)==2);
    drain_stop(&d);
    assert(drain_rr(&d)==3);
    Voices<3> v;
    for (Count i=0;i<3;++i) assert(v.vacant()==i && v.start(i));
    assert(!v.start(v.vacant()));
    assert(v.oldest([](Count i){return i!=0;})==1);
    for (unsigned i=0;i<70000;++i) assert(v.start(0));
    assert(v.rank(0)==3 && v.rank(1)==1 && v.finish(1));
    assert(!v.finish(1) && v.rank(2)==1 && v.vacant()==1);
    std::printf("ok %zu %zu %zu %zu\n",sizeof(F),sizeof(D),sizeof(Work),sizeof(v));
}
#endif

```

Run in Bash with GCC, Emscripten and Arm GNU installed.

```bash
set -e
flags="-std=c++17 -Wall -Wextra -Werror -I. -Os"
c++ $flags -fsanitize=undefined "$t/check.cpp" -o "$t/check"
"$t/check"
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
em++ $flags "$t/check.cpp" -sENVIRONMENT=node -o "$t/check.js"
node "$t/check.js"
for cpu in cortex-m0plus cortex-m33; do
 for extra in '' -DBANK; do
  arm-none-eabi-g++ $flags -mthumb -mcpu=$cpu -fno-exceptions -fno-rtti -DOBJECT $extra -c "$t/check.cpp" -o "$t/o"
  arm-none-eabi-size "$t/o"
  arm-none-eabi-nm -S "$t/o" |grep -E ' [BT] '
 done
done
```

Expected and observed with GCC 12.2.0 and UBSan then Emscripten 3.1.64 under Node, exit zero and no assertion failures. Fields are fence, drain, Work and three-slot index bytes.

```text
ok 16 16 16 8
ok 8 8 16 8
```

## 2. Remove the examples

```sh
echo '#include "contract.hpp"' | c++ -std=c++17 -Wall -Wextra -Werror -x c++ -fsyntax-only -
```

Expected and observed silent success. No consumer support, runtime library for a plugin host, demo, D03 or D04 header needed. Compiling a header alone cannot exercise dependent methods. The first test instantiates both single-entry forms.

## 3. Coverage

The [map](../v1/analysis.md) extends the [audit](../../D03/audit/coverage.csv). Verified 57 unit memberships against inventory 07 and all 90 unique capability names against catalogue 03. The audit's two service export failures now pass at the interface level. For the extra host replay make a scratch copy of the audit probe with the following mechanical substitutions and build it with the same host flags.

```sh
sed -e 's@../final/contract.hpp@contract.hpp@' -e 's/,false};/,Entries::pb};/' \
 -e '80s/,true};/,Entries::rr};/' -e '99s/,true};/,Entries::both};/' -e '79d' \
 -e 's/Fixed16::scale(p.in->sample\[i\],16384)/p.in->sample[i]\/2/' \
 -e 's/extension,Extension)/extension,Extension,pb)/' \
 -e 's/service_only,Job<Background>)/service_only,Job<Background>,rr)/' \
 -e 's/hasRR/entries/g;s/assert(equalWork(Background/assert(!equalWork(Background/' \
 -e '/Gain<>/d;s/Job<Synth<1>>/Voices<1>/;s/Job<Synth<3>>/Voices<3>/;s/background %zu synth/background %zu ranks/' \
 -e '/^int main/i MINIMIDI_JOB_V1(monitor,Job<Continuity>,both)' \
 ../../D03/audit/probe.cpp >"$t/all.cpp"
c++ -std=c++17 -Wall -Wextra -Werror -I. -DOMIT_PB -DEXPORT_SERVICE "$t/all.cpp" -o "$t/all"
"$t/all"
```

Expected and observed on x86-64

```text
restart 100 jobs source 4 history 16 background 24 ranks 4/8
source 12000 sink 6000 history 16384 echo 12000 RR 73
```

This checks portless PB plus RR, service without Ports, native mixed output and full-window rejection, source, sink and history wrap. Division checks the even test pulse only. The removed Gain equality and Synth sizes belong to the old consumer. No musical parity, interpreter, hardware timing, playback or V08 claim.

## 4. Planner uniformity

The same fits predicate accepts both providers within 32 bytes and rejects missing service capacity or a one-byte limit. The replay additionally rejects 50-event capacity for one full MIDI input. Changing the export token alone fails as expected with “entry mismatch” on GCC.

```sh
sed 's/(drain,D,rr)/(drain,D,both)/' "$t/check.cpp" |
 c++ -std=c++17 -Wall -Wextra -Werror -I. -x c++ -fsyntax-only -
```

This last command must exit nonzero. These are admission dimensions only. Follow the complete resource rule in analysis before deployment.

## 5. Unused cost

Arm GNU 12.2.1 relocatable objects, bytes measured by size with the commands above. Both contain both providers and just one global F. BANK adds three ranks, a count and an exported replacement operation.

| Target | baseline text / BSS | BANK text / BSS |
|---|---|---|
| M0+ | 196 / 8 | 264 / 16 |
| M33 | 164 / 8 | 236 / 16 |

Data zero throughout. nm shows fence_pb and drain_rr, no fence_rr or drain_pb. Their respective entry sizes stay 68 and 34 bytes on M0+, 58 and 32 on M33. BANK adds 8 bytes of state and 68 or 72 bytes of text in these objects. No bank, vtable, selector, audio copy or event walk in the minimal path. One active check per call and one range check per PB, plus null checks at native entry. Setup copy and state assignment occur at prepare. Empty C++ members and alignment can still cost bytes. No linked placement, full manager code size or cycle inference from this measurement.

## Revision 2 cross-check

Replayed the three [first-pass inputs](handoff.json) against this revision. From this folder, with t set as above and Emscripten loaded, use a fresh scratch directory without another contract.hpp. The planner source changes only its include path.

```bash
root=labs/contract-design/contracts/D03R
p=da844fd4f89405829b26459eb04893ea4da9bb58
r=ed892eb8b08b855573b1a615f87104d339990fcd
u=020b1c4d08d9758fde8ba3af270794b857f0e114
git show "$p:$root/reviews/planner-1/client.cpp" |
 sed 's@D03R/v1/contract.hpp@contract.hpp@' >"$t/planner.cpp"
git show "$r:$root/reviews/runtime-1/client.cpp" >"$t/runtime.cpp"
for file in examples.cpp support.hpp; do
 git show "$u:$root/consumers/1/$file" >"$t/$file"
done
flags="-std=c++17 -Wall -Wextra -Werror -I. -O2"
for n in planner runtime examples; do
 c++ $flags -fsanitize=undefined "$t/$n.cpp" -o "$t/$n"
 "$t/$n"
done
em++ $flags "$t/examples.cpp" -sENVIRONMENT=node -o "$t/examples.js"
node "$t/examples.js"
! c++ $flags -DBAD_RR -fsyntax-only "$t/planner.cpp"
! c++ $flags -DREJECT -fsyntax-only "$t/runtime.cpp"
```

Expected and observed normal outputs in order

```text
same=0 flag=0 victim=0 vacant=2 PB=3 RR=16 ranks=8 work=16
edge=-73 victim=1 sizes=3/3/8
ok solo=56 trio=88 slots=4/8 mixer=3 echo=24 meter=32
ok solo=32 trio=60 slots=4/8 mixer=3 echo=16 meter=32
```

The two negated commands require compiler failures. Observed “invalid rate or entry dimensions” and “no RR entry” respectively. These runs exercise the pinned first-pass fixtures only. The independent second pass remains open.
