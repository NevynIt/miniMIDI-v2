#include "D06/v2/contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::timing;
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

struct Clock {
    Cycles now=0;
    unsigned reads=0;
    Cycles operator()() noexcept { ++reads; return now; }
};
struct Observe {
    Block& recorded;
    Clock& timer;
    Cycles cost;
#ifdef SHORT_MEMBER
    Result sample(std::uint32_t b) const & noexcept {
#else
    Result sample(Block b) const & noexcept {
#endif
        recorded=b;
        timer.now+=cost;
        return Result::ok;
    }
};
struct Flush {
    unsigned grants=0;
    Result run() & noexcept { ++grants; return Result::idle; }
};
int main() {
    constexpr Block epoch=(Block{1}<<33)+19;
    Core cores[2];
    Clock t,peer;
    Block first{},second{};
    Observe a{first,t,201},b{second,t,30};
    Flush f,g;
    const Entry pb[]{Entry::bind<&Observe::sample>(a,200),Entry::bind<&Observe::sample>(b,30)};
    const Entry left[]{Entry::bind<&Flush::run>(f,40)};
    const Entry right[]{Entry::bind<&Flush::run>(g,40)};
    const Plan valid[]{{120000000,48000,230,40,400,60,pb,left},
                       {96000000,48000,0,40,800,80,{},right}};
    const Plan conflict[]{valid[0],{96000000,48000,0,40,800,80,{},left}};
    CHECK(Core::prepare(cores,valid,epoch));
    CHECK(!Core::prepare(cores,conflict,epoch));
    auto r=cores[0].tick(epoch,t);
    CHECK(r.accepted && r.pbOver && r.deferred && !r.late && !f.grants);
    CHECK(first==epoch && second==epoch && t.reads==6);
    auto p=cores[1].tick(epoch,peer);
    CHECK(p.turn==right && p.rr==Result::idle && g.grants==1 && peer.reads==3);
    const auto deferredReads=t.reads;
    t={};
    a.cost=200;
    r=cores[0].tick(epoch+1,t);
    CHECK(r.turn==left && !r.pbOver && f.grants==1 && second==epoch+1 && t.reads==7);
    std::printf("block=%llu grants=%u/%u reads=%u/%u/%u entry=%zu\n",
        static_cast<unsigned long long>(second),f.grants,g.grants,deferredReads,t.reads,peer.reads,sizeof(Entry));
}
