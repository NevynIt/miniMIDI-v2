#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::timing;
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)

struct Stamp {
    Block seen{};
    Result check(Block b) const & noexcept { return seen==b ? Result::idle : Result::fault; }
};
#ifdef COPY
Result record(Stamp s,Block b) noexcept {
#elif defined(NARROW)
Result record(Stamp& s,std::uint32_t b) noexcept {
#else
Result record(Stamp& s,Block b) noexcept {
#endif
    s.seen=b;
    return s.seen==b ? Result::ok : Result::fault;
}
int main() {
    Stamp state;
    const Entry pb[]={Entry::bind<&record>(state,30)};
    const Entry rr[]={Entry::bind<&Stamp::check>(state,20)};
    const Plan plans[]={{1500000,48000,30,20,100,50,pb,rr}};
    const Plan bad[]={{1500000,48000,29,20,100,50,pb,rr}};
    Core core[1];
    constexpr Block first=(Block{1}<<40)+7;
    CHECK(Core::prepare(core,plans,first) && !Core::prepare(core,bad));
    unsigned reads=0;
    auto clock=[&]() noexcept -> Cycles { ++reads; return 831; };
    auto r=core[0].tick(first,clock);
    CHECK(r.accepted && r.deferred && !r.turn && reads==4 && state.seen==first);
    reads=0;
    auto retry=[&]() noexcept -> Cycles { ++reads; return 830; };
    r=core[0].tick(first+1,retry);
    CHECK(r.turn==rr && r.rr==Result::idle && !r.failed && reads==5 && state.seen==first+1);
    std::printf("stamp=%llu reads=%u entry=%zu\n",static_cast<unsigned long long>(state.seen),reads,sizeof(Entry));
}
