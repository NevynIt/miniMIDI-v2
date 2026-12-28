#include "D09/v1/contract.hpp"
#include <cassert>
#include <cstdio>

using namespace minimidi;
using namespace minimidi::scripting;

struct Pending {
    Cycles seen{};
    Phase resume(Cycles n) noexcept {
        seen=n;
        return n ? Phase::waiting : Phase::done;
    }
};
struct Broken {
    unsigned calls{};
    Phase resume(Cycles n) noexcept {
        assert(n==220);
        ++calls;
        return Phase::failed;
    }
};

template<class P>
timing::Entry bindTurn(Task<P>& job, Cycles budget) {
    using J=Task<P>;
    calls::Bound<&J::rr> proof{7,calls::Path::service,1,budget};
    assert(!job.arm(proof,8,80) && !job.arm(proof,7,budget));
    assert(job.rr()==Result::idle && job.arm(proof,7,80));
    assert(job.offline()==Result::invalid);
    return timing::Entry::bind<&J::rr>(job,proof.cycles);
}

int main() {
    Pending p;
    Broken b;
    Task<Pending> a(p);
    Task<Broken> z(b);
    {
        using namespace timing;
        const Entry turns[]{bindTurn(a,200),bindTurn(z,300)};
        const Plan small[]{{48000000,48000,0,299,100,100,{},turns}};
        const Plan fit[]{{48000000,48000,0,300,100,100,{},turns}};
        Core core[1];
        assert(!Core::prepare(core,small) && Core::prepare(core,fit));
        const List both(turns);
        const Entry single[]{turns[1]};
        assert(!both.fitsLead(0,0,64) && List(single).fitsLead(0,0,64));
        auto clock=[]() noexcept -> Cycles { return 0; };
        assert(core->tick(0,clock).deferred==false && p.seen==120);
        assert(a.phase()==Phase::waiting && !a.take() && a.freeze());
        assert(core->tick(1,clock).rr==Result::fault && b.calls==1);
        auto r=core->tick(2,clock);
        assert(r.turn==turns && r.rr==Result::idle && p.seen==120);
        assert(core->tick(3,clock).turn==turns+1 && b.calls==1);
        assert(z.freeze());
    }
    assert(a.wake() && !a.wake() && a.offline()==Result::ok);
    assert(a.phase()==Phase::done && p.seen==0 && z.phase()==Phase::failed);
    assert(a.take()==&p && !a.take() && z.take()==&b);
    std::printf("tasks=%zu entries=%zu providers=%zu frozen=idle\n",
                sizeof(a)+sizeof(z),2*sizeof(timing::Entry),sizeof(p)+sizeof(b));
}
