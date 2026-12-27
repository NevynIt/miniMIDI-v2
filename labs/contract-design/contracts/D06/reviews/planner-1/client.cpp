#include "D06/v1/contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::timing;
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

struct Timer {
    Cycles now=0;
    unsigned reads=0;
    Cycles operator()() noexcept { ++reads; return now; }
};
struct Stamp { Block seen=0; };
#ifdef COPY_OWNER
Result stamp(Stamp s, Block b) noexcept {
#elif defined(SHORT_CLOCK)
Result stamp(Stamp& s, std::uint32_t b) noexcept {
#else
Result stamp(Stamp& s, Block b) noexcept {
#endif
    s.seen=b;
    return s.seen ? Result::ok : Result::invalid;
}
struct Step {
    Timer& t;
    unsigned calls=0;
    Result run() noexcept { t.now+=100; ++calls; return Result::ok; }
};

int main() {
    constexpr Block first=(Block{1}<<32)+7;
    Timer t;
    Stamp owner;
    Step service{t};
    const Entry pb[]{Entry::bind<stamp>(owner,500)};
    const Entry rr[]{Entry::bind<&Step::run>(service,100)};
    const Plan good[]{{48000000,48000,500,100,300,100,pb,rr}};
    const Plan bad[]{{48000000,48000,499,100,300,100,pb,rr}};
    Core core[1];
    CHECK(Core::prepare(core,good,first) && !Core::prepare(core,bad,first));
    CHECK(!core[0].tick(first+1,t).accepted && !t.reads);
    t.now=31501;
    auto r=core[0].tick(first,t);
    CHECK(r.accepted && !r.failed && r.deferred && !r.late && !service.calls);
    std::printf("expected=%llu seen=%llu\n",(unsigned long long)first,(unsigned long long)owner.seen);
    CHECK(owner.seen==first);
    t={31500,0};
    r=core[0].tick(first+1,t);
    CHECK(r.turn==rr && service.calls==1 && !r.rrOver && !r.deferred);
    CHECK(t.reads==5);
    const auto granted=t.reads;
    const Plan minimal[]{{48000000,48000,500,0,300,100,pb,{}}};
    CHECK(Core::prepare(core,minimal,first+2));
    t={};
    r=core[0].tick(first+2,t);
    CHECK(r.accepted && !r.turn && !r.deferred && t.reads==3);
    CHECK(good[0].turns.fitsLead(1,5,101) && !good[0].turns.fitsLead(1,5,100));
    Cadence watch(first,2);
    CHECK(watch.missed(first,false) && watch.missed(first+1,true));
    CHECK(!watch.missed(first+2,false));
    std::printf("reads=%u/%u calls=%u core=%zu plan=%zu entry=%zu cadence=%zu\n",
                t.reads,granted,service.calls,sizeof(Core),sizeof(Plan),sizeof(Entry),sizeof watch);
}
