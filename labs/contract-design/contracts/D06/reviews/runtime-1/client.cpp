#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::timing;
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)

struct Timer {
    Cycles now=0;
    unsigned reads=0;
    Cycles operator()() noexcept { ++reads; return now; }
};
struct Pulse {
    Timer& time;
    Cycles duration;
    Result run(Block) noexcept { time.now+=duration; return Result::ok; }
};
struct Flush {
    unsigned calls=0;
    Result step() noexcept { ++calls; return Result::idle; }
};
Report drive(Core& core,Block b,Timer& t) { return core.tick(b,t); }

int main() {
    Timer t;
    Pulse p{t,200};
    Flush f;
    const Entry pb[]={Entry::bind<&Pulse::run>(p,200)};
    const Entry rr[]={Entry::bind<&Flush::step>(f,100)};
    static_assert(period(1500000,48000)==1000);
    const Plan plans[]={{1500000,48000,200,100,150,50,pb,rr},
                        {1500000,48000,0,0,150,50,{},{}}};
    Core cores[2];
    CHECK(Core::prepare(cores,plans,9));
    const Plan conflict[]={plans[0],plans[0]};
    CHECK(!Core::prepare(cores,conflict,10));
    CHECK(!drive(cores[0],10,t).accepted && !t.reads);
    t.now=501;
    auto lag=drive(cores[0],9,t);
    CHECK(lag.deferred && !lag.pbOver && !lag.late && t.reads==4);
    t={500};
    auto exact=drive(cores[0],10,t);
    CHECK(exact.turn==rr && exact.rr==Result::idle && f.calls==1 && t.reads==5);
    t={};
    p.duration=201;
    auto over=drive(cores[0],11,t);
    CHECK(over.pbOver && over.deferred && !over.late && f.calls==1);
    Cadence service(11,2);
    CHECK(service.missed(11,false) && service.missed(12,true) && !service.missed(13,false));
    t={1001};
    auto empty=drive(cores[1],9,t);
    CHECK(empty.accepted && empty.late && t.reads==1);
    std::printf("lag=%d turns=%u over=%d late=%d sizes=%zu/%zu/%zu/%zu\n",
        lag.deferred,f.calls,over.pbOver,empty.late,sizeof(Core),sizeof(Entry),sizeof(Plan),sizeof(Report));
}
