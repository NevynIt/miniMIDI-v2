# D09 · Five tests

## 1. Independent extension

A private checksum continuation runs a 10000-iteration loop in real Lua 5.4.8. A native binding creates 200 strings and requests a complete collection. A second binding yields for a copied edit. The private command asks for 123 while the owner still reads 12. The D08 boundary clamps to 100. Only the matching receipt permits a wake. The lua_yieldk continuation receives the actual 100 and returns 50005100. Closing Lua leaves the owner at 100. A duplicate wake fails. The timer diagnostic separately exercises provider failure, idle, freeze, detach and failed admission.

## 2. Remove the examples

An isolated translation unit needs D04R and D06 with its D03R, D02 and D01 includes. No SDK, Lua or demonstration import. D08 is used only in the action probe. D05 supplies retirement semantics when devices are present. Keep the final folders beneath the same contracts root.

| Dependency | Git revision |
|---|---|
| D01 | 1849d20afadfa6b5a44754b4488567036c44d024 |
| D02 | 29dfd601b3bfb0fe36403539b1da50f6165921b1 |
| D03R | cdcf44caa919773c02e4480f445d1b9b5e8014ed |
| D04R | 921ae0ce9ee519f2e130042d43241aa90c8d2fc8 |
| D05 | 1bc8258189cd4e65068630f8813f5276ddeab685 |
| D06 | bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0 |
| D08 | a951ba5977f2c82794195c4a0312a0996f6f3ad8 |

## 3. Coverage

The [matrix](../v1/analysis.md) covers 57 units and 90 capabilities. The tests separate two kinds of evidence.

| Case | Executed result | Boundary of evidence |
|---|---|---|
| Long loop | 156 count-hook yields at interval 128 with resumed checksum | Stock host interpreter, no live grant |
| String, collector and native binding | Zero count hooks during the entire native operation. One host run took 35019 ns there | A variable elapsed interval invisible to the count hook. No target bound |
| Queued action | Waiting turn idle, old value visible until application, copied result resumes once | Serialized D08 control path only |
| Expiry and continuation | Synthetic 180 units split 80, 80, 20. Deferral preserves the D06 cursor. Dispatch of a frozen slot advances it while preserving provider state | Explicit safe-point model, no interrupt or stack switch |
| Late return | Injected 901 cycles after 100 PB cycles in a 1000-cycle period. Both rrOver and late asserted. Freeze prevents another call | Detects a returning violation only |
| Teardown | Eight PB calls in eight modeled releases, detached task cannot wake, applied value survives native close | Independent probes, no simultaneous physical execution |

The PB count and D08 value checks cover distinct invariants. They do not prove PB progress on a core stuck in a Lua C call. No available live Lua backend qualifies. Keep hardware preemption open for V06.

## 4. Planner uniformity

Use the same D06 entry for any admitted Lua provider. The synthetic grant checks build mismatch, PB path, missing cost and insufficient reserve before binding. One declared 100-cycle entry reserves 20 and exposes 80. PB costs 100, mandatory service 100 and guard 50. The latest turn start is 750. Start lag 651 plus PB 100 defers the second release. No cursor change or work stealing. The offline provider never arms. Numeric grants are arithmetic fixtures only.

## 5. Unused cost

The host wrapper occupied 16 bytes, wasm32 12. Fields are a borrowed provider pointer, cutoff and phase. There is no global registry, timer, instruction counter or implicit interpreter. A frozen scheduled task still costs one dispatch and idle check. Remove it from the prepared list to eliminate that cost. One eligible turn invokes the typed provider once. The empty Arm object includes only the header and declaration. The enabled build emits a wrapper with an unresolved provider call.

| Arm GNU 12.2.1 -Os | Omitted text | Enabled text | Data/BSS |
|---|---:|---:|---:|
| M0+ | 0 | 58 | 0/0 |
| M33 | 0 | 56 | 0/0 |

Relocatable bytes exclude task instances, provider implementation, context save, clocks, stack, heap, queue, D06 dispatch and linked helpers. These numbers cannot qualify a deadline.

## Reproduce

From D09/v2 set t to an absolute empty scratch directory. Save each C++ fence there under the indicated name. Use Bash, GCC 12.2, Arm GNU 12.2.1, Emscripten 3.1.64, Node and make. Keep assertions enabled. Use the Lua archive from Firmware/R261 at 22f8731571e90efe409096bc1509adcd447904e1. Only the diagnostic C++ units are instrumented with UBSan. Lua is a scratch build of the unmodified upstream static library.

### check.cpp

```cpp
#include "contract.hpp"
#include <cassert>
#include <cstdio>
using namespace minimidi;
using namespace minimidi::scripting;

struct Meter {
    unsigned used=0,seen=0;
    Result block() noexcept { ++seen; used+=100; return Result::ok; }
};
struct Probe {
    Meter& m;
    unsigned left=180;
    bool late=false;
    Phase resume(Cycles allowance) noexcept {
        assert(allowance==80);
        if (late) { m.used+=901; return Phase::ready; }
        unsigned work=left<allowance ? left : allowance;
        left-=work;
        m.used+=work+20;
        return left ? Phase::ready : Phase::done;
    }
};
using Job=Task<Probe>;
struct Error {
    Phase resume(Cycles) noexcept {return Phase::failed;}
};
int main(){
    Meter m;
    Probe p{m};
    Job job(p);
    constexpr calls::Bound<&Job::rr> bound{7,calls::Path::service,1,100};
    assert(job.rr()==Result::idle && p.left==180);
    assert(!job.arm(bound,6,20) && !job.arm(bound,7,100));
    auto wrong=bound;
    wrong.path=calls::Path::block;
    assert(!job.arm(wrong,7,20));
    wrong=bound; wrong.cycles=0;
    assert(!job.arm(wrong,7,20));
    assert(job.arm(bound,7,20) && !job.take() && job.offline()==Result::invalid);
    timing::Entry pb[]={timing::Entry::bind<&Meter::block>(m,100)};
    timing::Entry rr[]={timing::Entry::bind<&Job::rr>(job,bound.cycles)};
    timing::Plan plan[]={{1500000,48000,100,100,100,50,pb,rr}};
    timing::Core core[1];
    assert(timing::Core::prepare(core,plan));
    for(unsigned b=0;b<6;b++){
        m.used=b==1?651:0;
        if(b==2) assert(job.freeze());
        if(b==3) assert(job.arm(bound,7,20));
        auto report=core[0].tick(b,[&]() noexcept { return m.used; });
        assert(report.accepted && !report.failed && !report.rrOver && !report.late);
        assert(report.deferred==(b==1));
        if(b<=2) assert(p.left==100);
        if(b==3) assert(p.left==20);
        if(b==2 || b==5) assert(report.rr==Result::idle);
    }
    assert(!p.left && job.phase()==Phase::done && job.freeze());
    assert(job.take()==&p && !job.take() && !job.wake());
    // A provider violates its declaration. D06 can only report on return.
    Probe delayed{m};
    delayed.late=true;
    Job slow(delayed);
    assert(slow.arm(bound,7,20));
    timing::Entry bad[]={timing::Entry::bind<&Job::rr>(slow,bound.cycles)};
    timing::Plan retry[]={{1500000,48000,100,100,100,50,pb,bad}};
    assert(timing::Core::prepare(core,retry,6));
    m.used=0;
    auto over=core[0].tick(6,[&]() noexcept { return m.used; });
    assert(over.rrOver && over.late && slow.freeze());
    m.used=0;
    assert(core[0].tick(7,[&]() noexcept { return m.used; }).rr==Result::idle);
    assert(slow.take()==&delayed && m.seen==8);
    Error err;
    Task<Error> fault(err);
    assert(fault.offline()==Result::fault && fault.offline()==Result::idle);
    std::printf("blocks=%u job=%zu\n",m.seen,sizeof job);
}
```

### cost.cpp

```cpp
#include "contract.hpp"
using namespace minimidi::scripting;
struct Private { Phase resume(Cycles) noexcept; };
#ifdef ENABLE
extern "C" Result turn(Task<Private>& job) { return job.rr(); }
#endif
```

### lua.cpp

```cpp
#include "contract.hpp"
#include "../../D08/final/contract.hpp"
#include <lua.hpp>
#include <chrono>
#include <cassert>
#include <cstdio>
using namespace minimidi;
using namespace minimidi::scripting;
struct Host {
    lua_State* L=luaL_newstate();
    unsigned hooks=0,request=0,reply=0,inside=0;
    long long elapsed=0;
    static Host& self(lua_State* l) {return **static_cast<Host**>(lua_getextraspace(l));}
    static void stop(lua_State* l,lua_Debug*) {
        ++self(l).hooks;
        lua_yield(l,0);
    }
    static int native(lua_State* l){
        auto& h=self(l);
        const auto start=h.hooks;
        const auto before=std::chrono::steady_clock::now();
        for(int i=0;i<200;i++){
            lua_pushfstring(l,"test %d",i);
            lua_pop(l,1);
        }
        lua_gc(l,LUA_GCCOLLECT);
        const auto after=std::chrono::steady_clock::now();
        h.elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(after-before).count();
        h.inside=h.hooks-start;
        return 0;
    }
    static int continued(lua_State* l,int,lua_KContext){
        lua_pushinteger(l,self(l).reply);
        return 1;
    }
    static int ask(lua_State* l){
        self(l).request=unsigned(luaL_checkinteger(l,1));
        return lua_yieldk(l,0,0,continued);
    }
    Phase resume(Cycles budget) noexcept {
        assert(!budget);
        int n=0;
        int code=lua_resume(L,nullptr,0,&n);
        if(code==LUA_YIELD) return request ? Phase::waiting : Phase::ready;
        return code==LUA_OK ? Phase::done : Phase::failed;
    }
};
bool clamp(unsigned& x,const unsigned& v) noexcept { x=v>100?100:v; return true; }
int main(){
    Host h;
    auto* l=h.L;
    assert(l);
    *static_cast<Host**>(lua_getextraspace(l))=&h;
    lua_register(l,"native",Host::native);
    lua_register(l,"ask",Host::ask);
    assert(luaL_loadstring(l,"local s=0 for i=1,10000 do s=s+i end native() return s+ask(123)")==LUA_OK);
    lua_sethook(l,Host::stop,LUA_MASKCOUNT,128);
    Task<Host> job(h);
    for(int i=0;i<500 && job.phase()==Phase::ready;i++)
        assert(job.offline()==Result::ok);
    assert(job.phase()==Phase::waiting && h.request==123 && h.hooks>1 && !h.inside);
    std::printf("native_ns=%lld\n",h.elapsed);
    assert(job.offline()==Result::idle);
    Endpoint<ByteStream> port(1);
    auto session=port.attach();
    interaction::Peer peer(port);
    interaction::Edits<unsigned,unsigned,1> owner(12);
    using R=interaction::Result;
    assert(owner.submit(peer,session,1,0,h.request)==R::queued && owner.read()==12);
    auto receipt=owner.step<clamp>();
    assert(receipt.source.id==session.id && receipt.source.generation==session.generation);
    assert(receipt.sequence==1 && receipt.result==R::applied && receipt.revision==owner.revision());
    h.reply=owner.read(); h.request=0;
    assert(job.wake() && !job.wake());
    for(int i=0;i<8 && job.phase()==Phase::ready;i++) assert(job.offline()==Result::ok);
    assert(job.phase()==Phase::done && lua_tointeger(l,-1)==50005100);
    assert(port.detach(session) && job.take()==&h);
    lua_close(l);
    assert(owner.read()==100);
    std::printf("hooks=%u inside=%u applied=%u\n",h.hooks,h.inside,owner.read());
}
```

### Commands

```bash
set -e
flags="-std=c++17 -I. -Os -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags -fsanitize=undefined "$t/check.cpp" -o "$t/check"
"$t/check"
archive=/mnt/data/Firmware/R261/lua-5.4.8.tar.gz
echo "4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae  $archive" | sha256sum -c -
tar -xzf "$archive" -C "$t"
src="$t/lua-5.4.8/src"
make -s -C "$src" -j4 liblua.a
c++ $flags -fsanitize=undefined -I"$src" "$t/lua.cpp" "$src/liblua.a" -lm -o "$t/probe"
"$t/probe"
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
em++ $flags "$t/check.cpp" -sENVIRONMENT=node -o "$t/check.js"
node "$t/check.js"
for cpu in cortex-m0plus cortex-m33; do
 for mode in '' -DENABLE; do
  arm-none-eabi-g++ $flags -fno-exceptions -fno-rtti -mthumb -mcpu=$cpu $mode -c "$t/cost.cpp" -o "$t/o"
  arm-none-eabi-size "$t/o"
 done
done
```

Expected and observed silent include success, exit zero, archive checksum OK, Arm table above and these lines in order. The native_ns observation varies with the host and load.

```text
blocks=8 job=16
native_ns=35019
hooks=156 inside=0 applied=100
blocks=8 job=12
```

## Independent regression checks

Continue in the same shell and scratch directory after the Lua build. The planner include is redirected to the header under test. The runtime and consumer files run unchanged.

```bash
set -eu
base=labs/contract-design/contracts/D09
git show b403f994fd3159a0ff1e13ec03c073b1fea90e2e:$base/reviews/planner-1/client.cpp > "$t/original.cpp"
sed 's|D09/v1/contract.hpp|contract.hpp|' "$t/original.cpp" > "$t/planner.cpp"
git show 0c40b6611fb67e357ba8a0a40968d609f1728cea:$base/reviews/runtime-1/client.cpp > "$t/runtime.cpp"
for file in examples.cpp support.hpp; do
 git show d6057480f1f4d38503c714b09f3c33c7d94ce7fb:$base/consumers/1/$file > "$t/$file"
done
flags="-std=c++17 -I. -O2 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=undefined"
for unit in planner runtime; do
 c++ $flags "$t/$unit.cpp" -o "$t/$unit"
 "$t/$unit"
done
src="$t/lua-5.4.8/src"
c++ $flags -I"$src" "$t/examples.cpp" "$src/liblua.a" -lm -o "$t/cue"
timeout 5 "$t/cue"
```

Observed with GCC 12.2 on x86-64, all three exited zero under UBSan.

```text
tasks=32 entries=48 providers=8 frozen=idle
limit=69500 offline=0 detached=1 task=16
cue=3 turns=189 task=16 beat=2 mail=12
```

The two-entry check observes frozen slot zero idle on block two and slot one selected on block three. Both slots count against lead. The runtime check preserves a 70000 − 500 allowance without narrowing. The cue replay checks that only application changes the accent and a later error leaves beat three audible in the generated PCM. The separate checksum run measured 58849 ns in native work on this replay with zero hooks inside. This variation is why neither observation establishes a bound.
