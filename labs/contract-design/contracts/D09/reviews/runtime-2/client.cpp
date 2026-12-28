#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::scripting;
using namespace minimidi::timing;
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)

struct Stub {
    unsigned calls{};
    Phase resume(Cycles allowance) noexcept {
        if (allowance!=80) return Phase::failed;
        return ++calls==1 ? Phase::ready : Phase::done;
    }
};
struct Service {
    unsigned calls{};
    Result rr() noexcept { ++calls; return Result::ok; }
};

int main() {
    Stub vm;
    Service peer;
    using Job=Task<Stub>;
    Job task(vm);
    constexpr calls::Bound<&Job::rr> cost{7,calls::Path::service,1,100};
    CHECK(!task.arm(cost,7,100) && task.arm(cost,7,20));
    {
        const Entry slots[]={Entry::bind<&Job::rr>(task,cost.cycles),
                             Entry::bind<&Service::rr>(peer,40)};
        const Entry alone[]={slots[1]};
        CHECK(List(alone).fitsLead(0,0,64) && !List(slots).fitsLead(0,0,64));
        const Plan plans[]={{1500000,48000,0,100,100,50,{},slots}};
        Core cores[1];
        CHECK(Core::prepare(cores,plans));
        auto tick=[&](Block b,Cycles lag) {
            return cores[0].tick(b,[lag]() noexcept { return lag; });
        };
        CHECK(tick(0,751).deferred && !vm.calls);
        CHECK(tick(1,750).turn==slots && vm.calls==1 && task.phase()==Phase::ready);
        CHECK(task.freeze());
        CHECK(tick(2,0).turn==slots+1);
        auto idle=tick(3,0);
        CHECK(idle.turn==slots && idle.rr==Result::idle && vm.calls==1);
        CHECK(tick(4,0).turn==slots+1 && peer.calls==2);
        std::printf("idle=%d resumes=%u peer=%u\n",idle.rr==Result::idle,vm.calls,peer.calls);
    }
    CHECK(task.take()==&vm && !task.take());
}
