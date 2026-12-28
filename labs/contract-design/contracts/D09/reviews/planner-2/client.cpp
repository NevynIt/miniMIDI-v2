#include "D09/v2/contract.hpp"
#include <cassert>
#include <cstdio>

using namespace minimidi;
using namespace minimidi::scripting;
using namespace minimidi::timing;

template<Cycles Budget>
struct Probe {
    unsigned runs{};
    Phase resume(Cycles allowance) noexcept {
        assert(allowance==Budget-25);
        ++runs;
        return Phase::ready;
    }
};

template<Cycles Budget>
Entry prepareTurn(Task<Probe<Budget>>& job) {
    using Job=Task<Probe<Budget>>;
    calls::Bound<&Job::rr> bound{3,calls::Path::service,1,Budget};
    assert(!job.arm(bound,4,25));
    assert(job.arm(bound,3,25));
    return Entry::bind<&Job::rr>(job,bound.cycles);
}

int main() {
    Probe<150> a;
    Probe<100> b;
    Task<Probe<150>> first(a);
    Task<Probe<100>> second(b);
    {
        const Entry slots[]{prepareTurn(first),prepareTurn(second)};
        const Plan plans[]{{1500000,48000,0,150,50,50,{},slots}};
        Core cores[1];
        assert(Core::prepare(cores,plans));
        assert(!List(slots).fitsLead(1,0,127) && List(slots).fitsLead(1,0,128));
        auto tick=[&](Block i,Cycles delay) {
            return cores[0].tick(i,[delay]() noexcept { return delay; });
        };
        auto r=tick(0,751);
        assert(r.deferred && !r.turn && !a.runs && !b.runs);
        r=tick(1,750);
        assert(r.turn==slots && a.runs==1 && first.freeze());
        assert(tick(2,800).turn==slots+1 && b.runs==1);
        r=tick(3,750);
        assert(r.turn==slots && r.rr==Result::idle && a.runs==1);
        assert(tick(4,800).turn==slots+1 && b.runs==2);
        assert(second.freeze());
        const Entry remaining[]{slots[1]};
        assert(List(remaining).fitsLead(1,0,96));
    }
    assert(first.take()==&a && second.take()==&b);
    std::printf("runs=%u,%u task=%zu entry=%zu\n",a.runs,b.runs,sizeof(first),sizeof(Entry));
}
