# D04R · Five acceptance tests

## 1. Independent extension

Save this diagnostic as check.cpp in an empty scratch directory. A third-party span inspector has a C symbol, an ordinary C++ caller and a two-slot deferred path. The probe wires the same width operation into both, rejects an inverted range in the worker, recovers capacity before the older completion and rejects the obsolete echo. No host scheduler is simulated. The costs 6, 5 and 19 are synthetic units for checking arithmetic, never admission evidence.

```cpp
#include "contract.hpp"
using namespace minimidi::calls;
using U=std::uint32_t;
struct Span { U first=0,last=0; };
using Pool=Queue<Span,U,2>;
extern "C" U width(const Span* p) noexcept {
    return p && p->last>p->first ? p->last-p->first : 0;
}
static U pairWidth(Span a,Span b) noexcept { return width(&a)+width(&b); }
constexpr Bound<&width> one{7,Path::block,1,6};
constexpr auto pair=Bound<&pairWidth>{7,Path::block,2,5}.including(one,1,2);
constexpr Bound<&Pool::submit> offer{7,Path::service,Pool::capacity,19};
static_assert(pair.cycles==17 && pair.fits(7,Path::block,2,17));
static_assert(!pair.fits(7,Path::block,2,16) && !pair.fits(8,Path::block,2,20));
static_assert(offer.fits(7,Path::service,2,19) && !offer.fits(7,Path::block,2,19));
static_assert(!pair.including(offer,2).cycles && !pair.including(one,2).cycles);
static_assert(!pair.including(one,1,UINT32_MAX).including(one,1).cycles);
static_assert(!pair.including(Bound<&width>{7,Path::block,1,0},1).cycles);
extern "C" U combine(Span a,Span b) noexcept { return pairWidth(a,b); }
#ifdef ENABLE
Pool pool;
extern "C" U enqueue(const Span* s,Pool::Ticket* t) noexcept {
    return U(pool.submit(*s,*t));
}
#endif
#ifndef OBJECT
#include <cassert>
#include <cstdio>
int main() {
    Pool q,other;
    Pool::Ticket a,b,x,y;
    Span s{};
    U out=99;
    assert(combine({1,3},{4,7})==5);
    assert(q.submit({1,3},a)==Status::accepted);
    assert(q.submit({8,7},b)==Status::accepted);
    assert(q.submit({},a)==Status::busy && q.fail(a)==Status::stale);
    assert(other.poll(a,out)==Status::stale && q.poll(a,out)==Status::pending);
    assert(q.start(s,x)==Status::ok && s.first==1);
    U n=width(&s);
    assert(q.start(s,y)==Status::ok && !width(&s));
    assert(q.fail(y)==Status::ok && q.poll(b,out)==Status::failed && out==99);
    assert(q.submit({2,9},b)==Status::accepted && q.finish(y,8)==Status::stale);
    assert(q.start(s,y)==Status::ok && q.finish(y,width(&s))==Status::ok);
    assert(q.poll(b,out)==Status::ok && out==7);
    assert(q.finish(x,n)==Status::ok && q.poll(a,out)==Status::ok && out==2);
    assert(q.poll(a,out)==Status::stale && q.start(s,x)==Status::idle);
    std::printf("ok %u %u %zu %zu\n",pair.cycles,out,sizeof q,sizeof a);
}
#endif
```

## 2. Remove examples

Compile the include alone and run check.cpp using the commands below. The standalone header and this program require no other miniMIDI header. The include passed silently. No policy, concrete provider or example lives in the header.

## 3. Coverage

The [matrix](../v1/analysis.md) covers 57 units and 90 capabilities. Save the following as join.cpp. It tests failure after accepting a future receive. A D03R service-only job dispatches once and refuses launch. The D01 slot remains hidden until explicit failed retirement restores silence. No device or music implementation is involved.

```cpp
#include "contract.hpp"
#include "../../D03R/final/contract.hpp"
#include <cassert>
using namespace minimidi;
using namespace minimidi::calls;
using namespace minimidi::processing;
using Audio=Track<Pcm,4,1>;
using Q=Queue<Audio::Transfer<Pcm>,unsigned,1>;
struct Reject {
    using Setup=Q*;
    static constexpr Work work{0,0,0,0,0,Entries::rr};
    static bool valid(Setup q) { return q; }
    Result step(Setup q) {
        Audio::Transfer<Pcm> r{};
        Q::Ticket echo;
        if (q->start(r,echo)==Status::idle) return Result::idle;
        return q->fail(echo)==Status::ok ? Result::ok : Result::fault;
    }
};
int main() {
    alignas(64) Pcm cells[4]{};
    Audio audio;
    Q q;
    Q::Ticket t;
    Job<Reject> owner;
    assert(audio.prepare(cells) && owner.prepare(&q)==Result::ok);
    audio.edit(1)->sample[2]=8192;
    auto r=audio.receive(1);
    assert(r.data && q.submit(r,t)==Status::accepted);
    assert(owner.rr()==Result::ok && owner.rr()==Result::idle);
    unsigned bytes=96;
    assert(q.poll(t,bytes)==Status::failed && bytes==96 && !audio.read(1));
    assert(audio.complete(r.ticket,false) && audio.advance(1));
    for (auto v:audio.read()->sample) assert(v==0);
    owner.stop();
}
```

## 4. Planner uniformity

The same fits rule admits an unrelated service submission and a direct two-input caller. Static assertions reject budget 16 for 5 + 2 × 6, a different image, service from PB, oversized child work, overflow and missing evidence. The proof covers declared arithmetic only. Save as shapes.cpp for a syntax check of all required application signatures. The declarations have no implementation. Consumer owns execution of those applications.

```cpp
#include "contract.hpp"
#include "../../D03R/final/contract.hpp"
using namespace minimidi;
using namespace minimidi::calls;
struct Control {
    unsigned get() const noexcept;
    Status set(unsigned) noexcept;
    Status request(unsigned) noexcept;
    unsigned boundary() noexcept;
};
struct Target;
struct View;
void convert(const Pcm&,Target&) noexcept;
Status lookup(unsigned,View&) noexcept;
using Pending=Queue<unsigned,unsigned,2>;
template<auto F> constexpr bool shape() {
    return Bound<F>{1,Path::block,1,1}.fits(1,Path::block,1,1);
}
static_assert(shape<&Control::get>() && shape<&Control::set>());
static_assert(shape<&Control::request>() && shape<&Control::boundary>());
static_assert(shape<&convert>() && shape<&lookup>());
static_assert(shape<&Pending::submit>() && shape<&Pending::poll>());
```

## 5. Unused cost

Run in Bash from D04R/v2. Set t to the absolute scratch path containing all three files. The integration checks need sibling D03R/final at cdcf44caa919773c02e4480f445d1b9b5e8014ed, D02/final at 29dfd601b3bfb0fe36403539b1da50f6165921b1 and D01/final at 1849d20afadfa6b5a44754b4488567036c44d024. Use Emscripten 3.1.64, GCC 12.2.0, Arm GNU 12.2.1 and Node.

```bash
set -e
flags="-std=c++17 -Wall -Wextra -Werror -I. -Os"
echo '#include "contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags -fsanitize=undefined "$t/check.cpp" -o "$t/check"
"$t/check"
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
em++ $flags "$t/check.cpp" -sENVIRONMENT=node -o "$t/check.js"
node "$t/check.js"
for cpu in cortex-m0plus cortex-m33; do
 for extra in '' -DENABLE; do
  arm-none-eabi-g++ $flags -mcpu=$cpu -mthumb -fno-exceptions -fno-rtti -DOBJECT $extra -c "$t/check.cpp" -o "$t/o"
  arm-none-eabi-size "$t/o"
  arm-none-eabi-nm -SC "$t/o"
 done
done
c++ $flags -fsanitize=undefined "$t/join.cpp" -o "$t/join"
"$t/join"
em++ $flags "$t/join.cpp" -sENVIRONMENT=node -o "$t/join.js"
node "$t/join.js"
c++ $flags -fsyntax-only "$t/shapes.cpp"
```

Expected and observed, host with UBSan then WASM, inclusive cycles, first reply, pool bytes and ticket bytes

```text
ok 17 2 44 16
ok 17 2 44 12
```

Both integration runs and signature compilation exited zero silently. The direct Arm objects exposed only width and combine. Adding ENABLE introduced only pool and enqueue. No planner symbol, dynamic dispatch or unused queue. Bytes from size, zero initialized data section in all four builds.

| Target | Direct text / BSS | Enabled text / BSS |
|---|---|---|
| Cortex M0+ | 66 / 0 | 140 / 44 |
| Cortex M33 | 70 / 0 | 140 / 44 |

Enabling this submission costs 74 or 70 text bytes plus the two-slot pool. Tickets, payload, dispatch, service, synchronization, stack and terminal handling are extra. Relocatable body sizes give no execution guarantee. Additional negative checks on GCC reject both null function forms and zero capacity. A literal pointer comparison for non-null member entries failed to constant-evaluate under GCC UBSan. The type-based check now passes the valid probe and rejects typed nulls.

```bash
for decl in 'Bound<static_cast<void(*)()>(nullptr)> bad;' 'Queue<int,int,0> bad;' \
 'Bound<static_cast<Status(Queue<int,int,1>::*)(const int&,Queue<int,int,1>::Ticket&) noexcept>(nullptr)> bad;'; do
 if printf '#include "contract.hpp"\nusing namespace minimidi::calls;\n%s\n' "$decl" |
    c++ -std=c++17 -Wall -Wextra -Werror -x c++ -fsyntax-only -; then exit 1; fi
done
```

## Revision 2 · independent fixture replay

Run after the checks above from D04R/v2 in the linked repository. This extracts the three approved first-pass fixtures unmodified into scratch storage. Only the consumer uses D01. These first-pass replays supplement the five answers and leave the second pass independent.

```bash
root=labs/contract-design/contracts
p=e16bad76272556dd2889018cf9b6aeac422fbd5e
r=cc1f23597c57c3053d6c1df10f89e20ee218819a
u=974fea86eac44be8877a9ebcf992eaf11a18d214
out="$t/D04R/v2"
mkdir -p "$out" "$t/D01/final"
cp contract.hpp "$out/"
git show "$p:$root/D04R/reviews/planner-1/client.cpp" >"$out/planner.cpp"
git show "$r:$root/D04R/reviews/runtime-1/client.cpp" >"$out/runtime.cpp"
flags="-std=c++17 -Wall -Wextra -Werror -O2"
for n in planner runtime; do
 c++ $flags -fsanitize=undefined "$out/$n.cpp" -o "$t/$n"
 "$t/$n"
done
git show "1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp" >"$t/D01/final/contract.hpp"
for file in examples.cpp support.hpp; do
 git show "$u:$root/D04R/consumers/1/$file" >"$out/$file"
done
c++ $flags -fsanitize=undefined "$out/examples.cpp" -o "$t/consumer"
"$t/consumer"
em++ $flags "$out/examples.cpp" -sENVIRONMENT=node -o "$t/consumer.js"
node "$t/consumer.js"
```

Expected and observed, in order, with assertions enabled and no sanitizer findings

```text
inclusive=45 reply=8 pool=24 ticket=16 bound=16
sum=5 budget=11 reply=12 pool=20 ticket=16
cut=3 gain=0.50 cycles=256 level=4 routes=104 ticket=16 hit silence late busy failure ok
cut=3 gain=0.50 cycles=256 level=4 routes=104 ticket=12 hit silence late busy failure ok
```

These fixtures exercise the declared closure, refusal and recovery, typed conversion, splice selection and owner publication. The synthetic budgets do not certify runtime timing. The common profile fixture starts the late turn already silent. See [responses](responses.md) for the corresponding owner obligation.
