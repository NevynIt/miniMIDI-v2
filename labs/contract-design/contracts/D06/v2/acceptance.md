# D06 · Five acceptance tests

## 1. Independent extension

Save this diagnostic as check.cpp. Two independently driven cores use actual clock/rate pairs with synthetic job costs. A portless log stamp follows a variable-cost entry. A separate service watcher catches a missed turn without conflating it with a block fault. Recovery exercises the original cursor, stopped D03R state, reprepare, a returning RR overrun and direct binding of a service-only D03R job. The peer tick is interleaved offline. No threads or scheduler substitute.

```cpp
#include "contract.hpp"
#include "../../D05/final/contract.hpp"
#include <cassert>
#include <cstdio>
using namespace minimidi;
using namespace minimidi::timing;
struct Stamp {
    Cycles* time;
    Cycles cost;
    unsigned hits=0;
    Result run(Block) noexcept {
        ++hits;
        *time+=cost;
        return Result::ok;
    }
};
static Result step(Stamp& s,Block b) noexcept { return s.run(b); }
constexpr calls::Bound<&step> service{1,calls::Path::service,1,2000};
static_assert(service.fits(1,calls::Path::service,1,2000));
static_assert(period(144000000,48000)==96000 && period(125000000,48000)==83333);
static_assert(!period(UINT32_MAX,1) && !period(1,0));
struct Log {
    using Setup=Cycles*;
    static constexpr processing::Work work{0,0,0,0,0,processing::Entries::pb};
    static bool valid(Setup t) { return t; }
    struct Ports {};
    Result process(Setup t,Block,Ports) noexcept {
        *t+=500;
        return Result::ok;
    }
};
using Job=processing::Job<Log>;
static Result capture(Job& j,Block b) noexcept { return j.pb(b,{}); }
struct Service {
    using Setup=Cycles*;
    static constexpr processing::Work work{0,0,0,0,0,processing::Entries::rr};
    static bool valid(Setup t) { return t; }
    Result step(Setup t) noexcept { ++*t; return Result::idle; }
};
using Worker=processing::Job<Service>;
Worker worker;
constexpr Entry jobs[]={Entry::bind<&Worker::rr>(worker,2)};
int main() {
    Cycles t=0,u=0;
    auto time=[&]{return t;};
    auto peer=[&]{return u;};
    Stamp a{&t,1000},b{&t,100},c{&t,200},d{&u,300};
    Job log;
    assert(log.prepare(&t)==Result::ok);
    Entry pb[]={Entry::bind<&Stamp::run>(a,1000),Entry::bind<capture>(log,500)};
    Entry rr[]={Entry::bind<step>(b,2000),Entry::bind<step>(c,2000)};
    Entry other[]={Entry::bind<step>(d,service.cycles)};
    Core cores[2];
    Plan plans[]={{144000000,48000,0,2000,30000,4000,{},other},
                  {144000000,48000,1500,2000,5000,1000,pb,rr}};
    assert(plans[1].turns.fitsLead(1,3,131));
    assert(!plans[1].turns.fitsLead(1,3,130));
    assert(!plans[1].turns.fitsLead(UINT32_MAX,0,UINT32_MAX));
    auto rejected=[&](Plan bad) {
        Plan pair[]={plans[0],bad};
        assert(!Core::prepare(cores,pair));
    };
    Plan bad=plans[1];
    bad.pb=1499; rejected(bad);
    bad=plans[1]; bad.rr=1999; rejected(bad);
    bad=plans[1]; bad.service=UINT32_MAX; rejected(bad);
    bad=plans[1]; bad.rate=44100; rejected(bad);
    bad=plans[1]; bad.turns=other; rejected(bad);
    assert(Core::prepare(cores,plans));
    auto& cpu=cores[1];
    Cadence watch(1,2);
    auto r=cpu.tick(0,time);
    assert(r.accepted && !r.late && r.turn==rr && t==1600);
    assert(!watch.missed(0,false) && !cpu.tick(0,time).accepted);
    a.cost=1001; t=0;
    r=cpu.tick(1,time);
    assert(r.pbOver && r.deferred && !r.late && t==1501);
    assert(watch.missed(1,false));
    assert(cores[0].tick(0,peer).turn==other && u==300);
    a.cost=1000; t=86501;
    r=cpu.tick(2,time);
    assert(!r.pbOver && r.deferred && !r.late);
    t=86500;
    r=cpu.tick(3,time);
    assert(r.turn==rr+1 && watch.missed(3,true));
    t=0; a.cost=95501;
    r=cpu.tick(4,time);
    assert(t==96001 && r.late && r.deferred && a.hits==5);
    assert(!watch.missed(4,false));
    log.stop();
    t=0;
    r=cpu.tick(5,time);
    assert(r.failed && r.deferred);
    assert(log.prepare(&t)==Result::ok);
    a.cost=1000; t=0; b.cost=2001;
    r=cpu.tick(6,time);
    assert(r.turn==rr && r.rrOver && !r.late && !r.failed);
    log.stop();
    Core solo[1];
    Plan only[]={{125000000,48000,0,2,100,100,{},jobs}};
    t=0;
    assert(worker.prepare(&t)==Result::ok && Core::prepare(solo,only));
    auto idle=solo[0].tick(0,time);
    assert(idle.rr==Result::idle && idle.turn==jobs && t==1);
    worker.stop();
    std::printf("ok hits=%u peer=%u core=%zu plan=%zu entry=%zu report=%zu\n",
                a.hits,d.hits,sizeof cpu,sizeof(Plan),sizeof(Entry),sizeof r);
}
```

## 2. Remove examples

The isolated include compiled silently. Only D03R and its D02 and D01 headers are required. The diagnostics also include D05 for the range and D04R cost declaration. Keep the final folders beneath the same contracts root. Revisions are D03R cdcf44caa919773c02e4480f445d1b9b5e8014ed, D02 29dfd601b3bfb0fe36403539b1da50f6165921b1, D01 1849d20afadfa6b5a44754b4488567036c44d024, D04R 921ae0ce9ee519f2e130042d43241aa90c8d2fc8 and D05 1bc8258189cd4e65068630f8813f5276ddeab685.

## 3. Coverage

The [matrix](../v1/analysis.md) covers 57 units and 90 capabilities. Save as replay.cpp. Supply R214 golden.csv from 255a7591ce2cd9b9046bf023bbebdaa571d5e00c. Costs are trace inputs. The 1.5 MHz synthetic clock reproduces the original 1000-tick period. The 100 external ticks are modeled as elapsed lag. The comparison checks actual RR identity, total, both overruns, deferral and deadline on all 40 rows. It does not compare the old MIDI payload. STALL is a separate host-only diagnostic executed only under timeout. Entry confirmation followed by exit 124 demonstrates the need for independent intervention.

```cpp
#include "contract.hpp"
#include <cstdio>
#include <cassert>
using namespace minimidi;
using namespace minimidi::timing;
struct Probe {
    Cycles* now;
    Cycles pbCost,rrCost;
    Result pb(Block) noexcept {
#ifdef STALL
        std::puts("entered");
        std::fflush(stdout);
        volatile bool stuck=true;
        while (stuck) {}
#endif
        *now+=pbCost;
        return Result::ok;
    }
    Result rr() noexcept { *now+=rrCost; return Result::idle; }
};
int main() {
    unsigned frame,lane,a,b,id,cost,cursor,total,over,defer,slow,miss,n,word,count=0;
    for (unsigned trial=0;trial<5;++trial) {
        Cycles now=0;
        Probe x{&now,300,100},y{&now,200,100};
        Entry p[]={Entry::bind<&Probe::pb>(x,400),Entry::bind<&Probe::pb>(y,300)};
        Entry q[]={Entry::bind<&Probe::rr>(x,150),Entry::bind<&Probe::rr>(y,150)};
        Probe z=x,w=y;
        Entry pp[]={Entry::bind<&Probe::pb>(z,400),Entry::bind<&Probe::pb>(w,300)};
        Entry qq[]={Entry::bind<&Probe::rr>(z,150),Entry::bind<&Probe::rr>(w,150)};
        Core core[2];
        Plan plan[]={{1500000,48000,700,150,100,50,p,q},
                     {1500000,48000,700,150,100,50,pp,qq}};
        assert(Core::prepare(core,plan));
        for (unsigned block=0;block<4;++block) for (unsigned k=0;k<2;++k) {
            assert(std::scanf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u",
                &frame,&lane,&a,&b,&id,&cost,&cursor,&total,&over,&defer,&slow,&miss,&n,&word)==14);
            now=100;
            (k?z:x).pbCost=a; (k?w:y).pbCost=b;
            (k?z:x).rrCost=(k?w:y).rrCost=cost?cost:100;
            auto r=core[k].tick(block,[&]{return now;});
            assert(frame==32*block && lane==k && r.accepted && !r.failed);
            assert((r.turn ? unsigned(r.turn-(k?qq:q)) : 8)==id && now==total);
            assert(r.pbOver==over && r.deferred==defer && r.rrOver==slow && r.late==miss);
            ++count;
        }
    }
    std::printf("matched %u\n",count);
}
```

Save as dma.cpp. Replay 32 paired observations per placement from R275 06699f0bc69e7318ef0125c063de53ddacf7c3d8. A D05 descriptor remains active across the tick. Feed the archived call duration into PB and check the enclosing DMA span separately. The tiny output is a lifetime fixture. It does not reproduce the archived DMA payload, run a transfer engine or measure new traffic.

```cpp
#include "contract.hpp"
#include "../../D05/final/contract.hpp"
#include <cassert>
#include <cstdio>
using namespace minimidi;
using namespace minimidi::timing;
struct Sample {
    Cycles elapsed, cost;
    Result run(Block) noexcept { elapsed=cost; return Result::ok; }
};
int main() {
    Sample sample{};
    Entry pb[]={Entry::bind<&Sample::run>(sample,2100)};
    Plan plan[]={{144000000,48000,2100,0,16000,2000,pb,{}}};
    Core core[1];
    assert(Core::prepare(core,plan));
    hal::Pixels<1,1,hal::Format::rgb> pixel{};
    hal::Output lane(pixel.bytes,sizeof pixel.bytes);
    unsigned cost,span,n=0,late=0;
    while (std::scanf("%u %u",&cost,&span)==2) {
        hal::Output::Ticket a,b;
        hal::Output::Request request{};
        hal::Output::Ready ready{};
        assert(lane.submit(0,3,a)==calls::Status::accepted);
        assert(lane.start(request,b)==calls::Status::ok);
        sample={0,cost};
        auto r=core[0].tick(n++,[&]{return sample.elapsed;});
        assert(r.accepted && !r.late && !r.pbOver && span>=cost);
        assert(lane.finish(b,request.bytes)==calls::Status::ok);
        assert(lane.poll(a,ready)==calls::Status::ok);
        if (span>12000) ++late;
    }
    assert(n==64 && late==32);
    std::printf("spans %u above threshold %u\n",n,late);
}
```

## 4. Planner uniformity

The service-only core and combined core use one preparation pass. Negative assertions reject insufficient PB or RR, overflowing reservations, mismatched rates, shared mutable ownership, insufficient lead and an extreme deferral count. At release lag 86501 the full step would breach the protected allowance by one cycle. At 86500 it fits exactly. The 1001-cycle entry overruns by one while the later 500-cycle stamp still completes. A distinct 96001-cycle tick faults against 96000. Admission remains conditional on independently justified workload and interference evidence.

## 5. Unused cost

Save as cost.cpp. This exposes actual prepare and tick bodies against a volatile timing input. WATCH adds a separately called progress monitor.

```cpp
#include "contract.hpp"
using namespace minimidi::timing;
Core cpu[1];
extern "C" bool setup(const Plan (&p)[1]) { return Core::prepare(cpu,p); }
extern "C" void run(Report* r,minimidi::Block b,volatile Cycles* clock) {
    *r=cpu[0].tick(b,[&]{return *clock;});
}
#ifdef WATCH
Cadence watch(1,3);
extern "C" bool check(minimidi::Block b,bool progress) {
    return watch.missed(b,progress);
}
#endif
```

Run in Bash from D06/v2 with t set to the absolute scratch directory containing the four files. Use GCC 12.2, Arm GNU 12.2.1, Emscripten 3.1.64, Node, Python 3 and GNU timeout. The trace paths refer to the read-only local Firmware archive.

```bash
set -e
flags="-std=c++17 -Wall -Wextra -Werror -I. -Os"
echo '#include "contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags -fsanitize=undefined "$t/check.cpp" -o "$t/check"
"$t/check"
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
em++ $flags "$t/check.cpp" -sENVIRONMENT=node -o "$t/check.js"
node "$t/check.js"
trace=/mnt/data/Firmware/R214/golden.csv
c++ $flags -fsanitize=undefined "$t/replay.cpp" -o "$t/replay"
"$t/replay" < "$trace"
c++ $flags -DSTALL "$t/replay.cpp" -o "$t/stall"
code=0
timeout 1s "$t/stall" < "$trace" > "$t/stalled" || code=$?
test "$code" = 124
grep -x entered "$t/stalled"
for cpu in cortex-m0plus cortex-m33; do
 for extra in '' -DWATCH; do
  arm-none-eabi-g++ $flags -mthumb -mcpu=$cpu -fno-exceptions -fno-rtti $extra -c "$t/cost.cpp" -o "$t/o"
  arm-none-eabi-size "$t/o"
  arm-none-eabi-nm -SC "$t/o" | grep -E 'run$|watch$|cpu$|check$| U '
 done
done
python3 - <<'PY' > "$t/spans"
import json
for b in (0,1):
    d=json.load(open(f'/mnt/data/Firmware/R275/m1{b}.json'))
    for cost,span in zip(d['rows'][3],d['span'][3]):
        print(cost,span)
PY
c++ $flags -fsanitize=undefined "$t/dma.cpp" -o "$t/dma"
"$t/dma" < "$t/spans"
```

Expected and observed, omitting object listings

```text
ok hits=7 peer=1 core=32 plan=56 entry=24 report=24
ok hits=7 peer=1 core=24 plan=40 entry=12 report=16
matched 40
entered
spans 64 above threshold 32
```

| Arm object | text/data/BSS without watch | with watch | run symbol both |
|---|---|---|---|
| M0+ | 740/0/24 | 824/16/24 | 420 |
| M33 | 718/0/24 | 790/16/24 | 400 |

Bytes at -Os, relocatable objects. Both expose division helpers for setup. The tick path has no period division. No watch storage or monitor calls in the minimal build. Charge live plan, entries, returned report, timer, stack, helpers and actual synchronization separately. The shared tick retains list checks and a cursor even with no turns. No cycle upper bound follows from symbol size or replay.

## Binding regressions for tests 1, 2 and 4

Run from D06/v2 in Bash with the same scratch directory. The planner probe changes only its include path. All three inputs use the exact commits in handoff.json. The two invalid planner builds must fail at bind. The last translation unit checks a const member and rejects a narrow member, a potentially throwing member and an implicitly convertible result separately.

~~~bash
set -e
base=labs/contract-design/contracts/D06
git show 287e5fe21bef5bd20ee3fa09d18b363d4ff66cb2:$base/reviews/planner-1/client.cpp |
  sed 's|D06/v1/contract.hpp|contract.hpp|' > "$t/planner.cpp"
git show e09eca4d2040e394bd62c5f968ab08f1a3bd4fbd:$base/reviews/runtime-1/client.cpp > "$t/runtime.cpp"
for name in examples.cpp support.hpp; do
  git show f077371378f626d47ef8729c62d6a076d5e511e6:$base/consumers/1/$name > "$t/$name"
done
flags="-std=c++17 -Wall -Wextra -Werror -I. -O2"
for src in planner runtime examples; do
  c++ $flags "$t/$src.cpp" -o "$t/client"
  "$t/client"
done
cat > "$t/member.cpp" <<'CPP'
#include "contract.hpp"
using namespace minimidi;
using namespace minimidi::timing;
struct Proxy { operator Result() const noexcept; };
struct Owner {
#if defined(SHORT_MEMBER)
    Result run(std::uint32_t) const noexcept;
#elif defined(THROWING)
    Result run(Block) const;
#elif defined(PROXY)
    Proxy run(Block) const noexcept;
#else
    Result run(Block) const & noexcept;
#endif
};
Owner owner;
constexpr auto entry = Entry::bind<&Owner::run>(owner,1);
static_assert(sizeof entry == sizeof(Entry));
CPP
c++ $flags -fsyntax-only "$t/member.cpp"
for opt in COPY_OWNER SHORT_CLOCK SHORT_MEMBER THROWING PROXY; do
  src=member
  case $opt in COPY_OWNER|SHORT_CLOCK) src=planner;; esac
  if c++ $flags -D$opt -fsyntax-only "$t/$src.cpp" 2>"$t/log"; then exit 1; fi
  grep 'static assertion failed: bind' "$t/log"
done
~~~

Expected and observed on GCC host, followed by two free function and three member signature diagnostics. The original D03R service member and free PB capture also ran in check.cpp.

~~~text
expected=4294967303 seen=4294967303
reads=3/5 calls=1 core=32 plan=56 entry=24 cadence=16
lag=1 turns=1 over=1 late=1 sizes=32/24/56/24
ok period=100000 snapshot=2 miss late core=32 entry=24 cadence=16
~~~
