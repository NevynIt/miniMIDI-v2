#include "contract.hpp"
#include <cstdio>
using namespace minimidi::calls;
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

struct Limits {
    unsigned high;
    bool allows(unsigned n) const noexcept { return n<=high; }
};
extern "C" bool pairFits(const Limits& s,unsigned a,unsigned b) noexcept {
    return s.allows(a) && s.allows(b);
}
extern "C" bool fourFit(const Limits& s,const unsigned* v) noexcept {
    return pairFits(s,v[0],v[1]) && pairFits(s,v[2],v[3]);
}
struct Span { unsigned begin=0, end=0; };
using Pool=Queue<Span,unsigned,1>;

// Synthetic admission inputs only.
constexpr Bound<&Limits::allows> leaf{7,Path::block,1,6};
constexpr Bound<pairFits> root{7,Path::block,2,5};
constexpr Bound<&Pool::submit> submit{7,Path::service,Pool::capacity,19};
constexpr auto total=root.including(leaf,1,2);
constexpr Bound<fourFit> group{7,Path::service,4,11};
constexpr auto inclusive=group.including(total,2,2);
static_assert(inclusive.cycles==45 && inclusive.fits(7,Path::service,4,45));
static_assert(!inclusive.fits(7,Path::block,4,45) && !inclusive.fits(7,Path::service,1,44));
static_assert(!group.including(total,3,2).cycles);
static_assert(total.cycles==17 && total.fits(7,Path::block,2,17));
static_assert(!total.fits(7,Path::block,2,16) && !total.fits(8,Path::block,2,17));
static_assert(!total.fits(7,Path::block,3,17) && !root.including(submit,1).cycles);
static_assert(!root.including(leaf,1,UINT64_MAX).including(leaf,1).cycles);
static_assert(submit.fits(7,Path::service,1,19) && !submit.fits(7,Path::block,1,19));

#ifndef DIRECT_ONLY
Pool pool;
int main() {
    Limits s{32};
    CHECK(!pairFits(s,0,33) && pairFits(s,0,32));
    unsigned v[]{0,32,8,16};
    CHECK(fourFit(s,v));
    Pool::Ticket a,b,x;
    Span descriptor;
    unsigned reply=91;
    CHECK(pool.submit({0,32},a)==Status::accepted);
    CHECK(pool.start(descriptor,x)==Status::ok && descriptor.end==32);
    CHECK(pool.fail(x)==Status::ok && pool.submit({},b)==Status::busy);
    CHECK(pool.poll(a,reply)==Status::failed && reply==91);
    CHECK(pool.submit({8,16},b)==Status::accepted);
    CHECK(pool.finish(x,99)==Status::stale && pool.poll(b,reply)==Status::pending);
    CHECK(pool.start(descriptor,x)==Status::ok && descriptor.begin==8);
    CHECK(pool.finish(x,8)==Status::ok && pool.poll(b,reply)==Status::ok && reply==8);
    std::printf("inclusive=%u reply=%u pool=%zu ticket=%zu bound=%zu\n",
                unsigned(inclusive.cycles),reply,sizeof pool,sizeof x,sizeof total);
}
#endif
