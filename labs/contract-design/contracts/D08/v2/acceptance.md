# D08 · Five executable checks

## 1. Independent extension

A calibration client proposes a pair of measurement limits. The reducer tentatively replaces both fields, then detects inversion. The first request returns refused with the original 0–100 bounds and revision zero. The same owner accepts 10–90 next. The intent and state are typed records. No central action ID allocation or client queue. The other diagnostic uses a two-slot selection under pressure.

## 2. Remove the examples

The isolated translation unit uses D02 and its D01 dependency only. Additional probes consume D05 normalized controls and pixels, D04R cost declarations and D06 period arithmetic. D07 supplies publication context only. Keep the final folders beneath the same contracts root. Revisions follow.

| Contract | Commit |
|---|---|
| D01 | 1849d20afadfa6b5a44754b4488567036c44d024 |
| D02 | 29dfd601b3bfb0fe36403539b1da50f6165921b1 |
| D03R | cdcf44caa919773c02e4480f445d1b9b5e8014ed |
| D04R | 921ae0ce9ee519f2e130042d43241aa90c8d2fc8 |
| D05 | 1bc8258189cd4e65068630f8813f5276ddeab685 |
| D06 | bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0 |
| D07 | e24f4cba9bb49f2fe8a32910b4ad818aa23fd4bd |

## 3. Coverage

The [matrix](../v1/analysis.md) covers 57 units and 90 capabilities. These are conformance inputs for the Consumer Engineer's scenarios. No production controller or demo.

| Scenario | Executed | Limit |
|---|---|---|
| Knob to shared value | D05 axis at offset 24 maps to 100. Earlier offset refused. Out-of-range set leaves 100, later direct write gives 32 | Pickup, scaling curve and actual sample dispatch external |
| APC route and two controllers | MIDI and byte endpoints propose selections against revision zero. Old selection persists until step. First wins, second stale. Busy retry then reducer refusal | Prepared index stands for a whole route set. No hardware parsing or audio graph |
| Held disconnect | Two independent C4 captures. Replacement denied. Failed send retains first, then D02 accepts its release. Second stays held. Old queued edit expires after detach | Exact delivery beyond a merged destination remains unknown |
| Pixels | RGB first channel reads applied 3 after stale and refused edits | No wire transfer |
| BIOS | Return a scratch allocation once, verify null on retry | Driver shutdown is a precondition |
| Headless editor | No display dependency in the independent selection scope. Index 2 changes to 7 only on owner step | No full score loading |
| Surface race | R240 all 29 rows compared, including unchanged clamp, duplicate, queue pressure and reconnect | Reads represent two synchronous observations, no network timing |

## 4. Planner uniformity

Both scopes use the same direct boundary operation with independent state, intent and depth. D04R check uses illustrative profile 1 and cost 100, refusing two units against a one-unit bound. A 150 MHz core at 48 kHz gets 100000 cycles. Neither figure measures execution. Charge all calls, mailbox service and feedback explicitly. An accepted tail with two queued entries needs two serviced boundaries if only one step runs per boundary. Reserve the actual cut for time-critical swaps. Check whole-state lifetime, unique endpoint generation, target release capacity and candidate bytes offline.

## 5. Unused cost

The scalar-only wrapper has one 2-byte value. The held byte slot occupies 2 bytes. The sample two-slot edit domain costs 80 bytes on x86-64 or 60 on wasm32, plus 24 or 16 per peer. One 20-byte receipt is returned by value. Optional boot storage is one pointer plus separately owned work. No display, BIOS, session table, heap or per-sample dispatch is required for a local value. A queued submission copies one intent and invokes the endpoint checker. A live matching step checks again and copies one state for tentative reduction. A changed candidate is assigned back. Review actual generated copies and stack for each shape.

| Arm GNU 12.2.1 -Os text bytes | Local only | Local plus submit and step |
|---|---:|---:|
| M0+ | 14 | 304 |
| M33 | 12 | 302 |

Relocatable wrappers with zero data/BSS exclude stored objects, endpoint construction and checker implementation, caller, linked helpers, device traffic and synchronization. No timing qualification.

## Reproduce

From D08/v2 set t to an absolute scratch directory and save the three C++ fences under the indicated names. Use Bash, GCC 12.2, Arm GNU 12.2.1, Emscripten 3.1.64 and Node with assertions enabled. Use R240 golden.csv at revision f6f7230312844a3f0c2db4114e0f757567534cf2. The replay adapts the order of the R240 parity fixture and its numeric status encoding for comparison. Unknown wire ID rejection and outstanding-count instrumentation belong to the probe. D08 owns admission, state, sequence and revision decisions.

### check.cpp

```cpp
#include "contract.hpp"
#include "../../D05/final/contract.hpp"
#include "../../D06/final/contract.hpp"
#include <cassert>
#include <cstdio>
using namespace minimidi;
using namespace minimidi::interaction;
using Level=Value<struct Gain,0,100>;
using Switch=Edits<unsigned,unsigned,2>;
static bool limit(unsigned& x,const unsigned& proposed) noexcept {
    x=proposed;
    return proposed<8;
}
static_assert(timing::period(150000000,48000)==100000);
constexpr calls::Bound<limit> cost{1,calls::Path::block,1,100};
static_assert(cost.fits(1,calls::Path::block,1,100) && !cost.fits(1,calls::Path::block,2,200));
struct Range { short low,high; };
bool operator==(Range a,Range b) noexcept {return a.low==b.low && a.high==b.high;}
bool calibrate(Range& x,const Range& proposed) noexcept {
    x=proposed;
    return x.low<x.high;
}
int main(){
    Level knob;
    hal::Controls<2> controls;
    assert(controls.append(hal::Kind::axis,7,65535,24)==calls::Status::ok);
    assert(controls.append(hal::Kind::axis,7,0,23)==calls::Status::invalid);
    assert(knob.set(controls[0].x*100/65535));
    assert(!knob.set(101) && knob.get()==100);
    assert(knob.set(32) && knob.get()==32);
    Endpoint<MidiWindow> pads(7);
    Endpoint<ByteStream> web(8);
    auto a=pads.attach(),b=web.attach();
    Peer first(pads),second(web);
    Switch pair(0);
    assert(pair.submit(first,a,1,0,3)==Result::queued);
    assert(pair.submit(second,b,1,0,5)==Result::queued);
    assert(pair.submit(first,a,2,1,9)==Result::busy);
    assert(pair.read()==0);
    auto r=pair.step<limit>();
    assert(r.source.id==7 && r.sequence==1 && r.revision==1 && r.result==Result::applied);
    assert(pair.submit(first,a,2,1,9)==Result::queued);
    assert(pair.step<limit>().result==Result::stale);
    assert(pair.step<limit>().result==Result::refused && pair.read()==3);
    hal::Pixels<1,1,hal::Format::rgb> pixel{};
    assert(pixel.put(0,0,pair.read(),0,0) && pixel.bytes[0]==3);
    assert(pair.submit(first,a,3,1,6)==Result::queued);
    Held<Byte> key,other;
    assert(key.capture(60) && other.capture(60) && !key.capture(62));
    assert(!key.release([](const Byte&) noexcept {return false;}));
    MidiWindow release{};
    assert(key.release([&](const Byte& pitch) noexcept {
        return release.append(0,{0x80,pitch,0})==Delivery::ok;
    }));
    assert(!key.get() && *other.get()==60 && release[0].message.release());
    assert(pads.detach(a));
    auto newer=pads.attach();
    assert(pair.step<limit>().result==Result::offline && pair.read()==3);
    assert(pair.submit(first,a,4,1,1)==Result::offline);
    assert(pair.submit(first,newer,1,1,1)==Result::queued);
    assert(pair.step<limit>().result==Result::applied && pair.read()==1);
    // Independent headless edit of a prepared index at a chosen boundary.
    Switch index(2);
    assert(index.submit(second,b,2,0,7)==Result::queued && index.read()==2);
    assert(index.step<limit>().result==Result::applied && index.read()==7);
    // A second scope gets its own sequence stream on the same connection.
    Peer calibration(web);
    Edits<Range,Range,1> bounds({0,100});
    assert(bounds.submit(calibration,b,1,0,{90,10})==Result::queued);
    assert(bounds.step<calibrate>().result==Result::refused);
    assert(bounds.read().low==0 && bounds.read().high==100 && !bounds.revision());
    assert(bounds.submit(calibration,b,2,0,{10,90})==Result::queued);
    assert(bounds.step<calibrate>().result==Result::applied);
    assert(bounds.read().low==10 && bounds.read().high==90);
    unsigned scratch=7;
    Startup<unsigned> bios(scratch);
    assert(bios.get()==&scratch && bios.take()==&scratch);
    assert(!bios.get() && !bios.take());
    std::printf("ok value=%zu held=%zu peer=%zu edits=%zu receipt=%zu boot=%zu\n",
        sizeof knob,sizeof key,sizeof first,sizeof pair,sizeof r,sizeof bios);
}
```

### cost.cpp

```cpp
#include "contract.hpp"
using namespace minimidi::interaction;
using Local=Value<struct Unit,0,127>;
extern "C" bool writeLocal(Local& x,int v) { return x.set(v); }
#ifdef MULTI
using Group=Edits<unsigned,unsigned,2>;
static bool valid(unsigned& x,const unsigned& v) noexcept { x=v; return v<=127; }
extern "C" Result send(Group& g,Peer& p,minimidi::Session s,unsigned n,unsigned v){
    return g.submit(p,s,n,0,v);
}
extern "C" void apply(Group& g,Receipt& out) { out=g.step<valid>(); }
#endif
```

### replay.cpp

```cpp
#include "contract.hpp"
#include <cassert>
#include <cstdio>
using namespace minimidi;
using namespace minimidi::interaction;
struct State { unsigned level,mute; };
bool operator==(State a,State b) noexcept {return a.level==b.level && a.mute==b.mute;}
struct Edit { unsigned id,value; };
bool reduce(State& x,const Edit& e) noexcept {
    if(e.id==1) x.level=e.value>100?100:e.value;
    else x.mute=e.value;
    return x.mute<=1;
}
int main(){
    Endpoint<ByteStream> left(1),right(2);
    Session a=left.attach(),b=right.attach();
    Peer p(left),q(right);
    Edits<State,Edit,4> owner({64,0});
    unsigned depth=0,rows=0;
    auto row=[&](unsigned status) {
        const auto x=owner.read();
        unsigned values[]={status,owner.revision(),x.level,x.mute,a.generation,depth,
                            owner.revision(),x.level,x.mute,b.generation,depth};
        for(auto v:values){
            unsigned input;
            assert(std::scanf("%u",&input)==1 && input==v);
            int c=std::getchar(); assert(c==',' || c=='\n');
        }
        ++rows;
    };
    auto send=[&](Peer& peer,Session s,unsigned n,unsigned rev,Edit e){
        if(e.id>2){row(7);return;}
        auto r=owner.submit(peer,s,n,rev,e);
        if(r==Result::queued){++depth;row(1);}
        else if(r==Result::duplicate) row(5);
        else if(r==Result::offline) row(6);
        else {assert(r==Result::busy);row(9);}
    };
    auto step=[&](){
        auto r=owner.step<reduce>();
        if(r.result!=Result::idle) --depth;
        switch(r.result){
            case Result::idle:row(0);break;
            case Result::applied:row(2);break;
            case Result::unchanged:row(3);break;
            case Result::stale:row(4);break;
            case Result::offline:row(6);break;
            case Result::refused:row(8);break;
            default:assert(false);
        }
    };
    send(p,a,1,0,{1,127});send(p,a,1,0,{1,127});send(q,b,1,0,{1,50});
    step();step();send(q,b,1,0,{1,50});send(q,b,2,1,{1,120});step();
    send(p,a,2,1,{2,1});auto old=a;
    assert(left.detach(a));a=left.attach();row(a.generation);
    send(p,old,2,1,{2,1});step();step();
    send(p,a,1,1,{2,2});step();send(p,a,2,1,{2,1});step();send(p,a,3,2,{3,1});
    for(unsigned i=3;i<7;i++)send(q,b,i,2,{1,75});
    send(q,b,7,2,{1,80});step();send(q,b,7,2,{1,80});
    for(int i=0;i<4;i++)step();
    assert(rows==29 && std::getchar()==EOF);
    std::puts("matched 29");
}
```

### Commands

```bash
set -e
flags="-std=c++17 -I. -Os -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags -fsanitize=undefined "$t/check.cpp" -o "$t/check"
"$t/check"
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
em++ $flags "$t/check.cpp" -sENVIRONMENT=node -o "$t/check.js"
node "$t/check.js"
for cpu in cortex-m0plus cortex-m33; do
 for mode in '' -DMULTI; do
  arm-none-eabi-g++ $flags -fno-exceptions -fno-rtti -mthumb -mcpu=$cpu $mode -c "$t/cost.cpp" -o "$t/o"
  arm-none-eabi-size "$t/o"
 done
done
c++ $flags -fsanitize=undefined "$t/replay.cpp" -o "$t/replay"
"$t/replay" < /mnt/data/Firmware/R240/golden.csv
```

Expected and observed silent include success, exit zero, the Arm sizes above and these output lines in host, Node and host replay order.

```text
ok value=2 held=2 peer=24 edits=80 receipt=20 boot=8
ok value=2 held=2 peer=16 edits=60 receipt=20 boot=4
matched 29
```

## Reducer portability and first-pass regressions

Run from D08/v2 with the same scratch directory. The planner probe changes only its include path. Consumer sources are unchanged. The null control explicitly instantiates step even on an empty domain. Both builds must fail at the intended assertion.

```bash
set -e
base=labs/contract-design/contracts/D08
git show fed5a0c7c425a95230afe255e92040fd3a207b99:$base/reviews/planner-1/client.cpp |
  sed 's|D08/v1/contract.hpp|contract.hpp|' > "$t/planner.cpp"
git show f912e52a3015f32d3006f6632fce44f0c0324c82:$base/reviews/runtime-1/client.cpp > "$t/runtime.cpp"
for n in examples.cpp support.hpp; do
  git show e12da621cb5a3e00f2e64803189c924018a4d7c6:$base/consumers/1/$n > "$t/$n"
done
cat > "$t/null.cpp" <<'CPP'
#include "contract.hpp"
void reject(minimidi::interaction::Edits<int,int,1>& edits) {
    (void)edits.step<nullptr>();
}
CPP
flags="-std=c++17 -I. -O2 -Wall -Wextra -Werror"
for mode in '' '-fsanitize=undefined -fno-sanitize-recover=undefined'; do
  for name in planner runtime examples; do
    extra=""
    if test "$name" = runtime; then extra=-DSHARED; fi
    c++ $flags $mode $extra "$t/$name.cpp" -o "$t/client"
    "$t/client"
  done
  if c++ $flags $mode -c "$t/null.cpp" -o "$t/null.o" 2>"$t/error"; then exit 1; fi
  grep 'static assertion failed: step requires a non-null reducer' "$t/error"
done
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
em++ $flags "$t/examples.cpp" -sENVIRONMENT=node -o "$t/examples.js"
node "$t/examples.js"
```

Expected and observed on GCC 12.2 x86-64 in each mode. All three positive clients exit zero. The negative build exits nonzero with the diagnostic shown without its location.

```text
depth=1 domain=48 endpoint=524
depth=3 domain=112 endpoint=144
value=2 peer=24 receipt=20
pair=3/-4 revision=1 sizes=2/24/80
ok level=2 held=2 board=80 editor=48 peer=24 pixels=6
error: static assertion failed: step requires a non-null reducer
```

The same consumer under Node printed `ok level=2 held=2 board=60 editor=44 peer=16 pixels=6`. The pedal extension, refused span rollback, busy retry, competing route, release retry, latched Panic and startup guard assertions passed. The first-pass hardware and integration limits still apply.
