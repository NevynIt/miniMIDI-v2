#include "contract.hpp"
#include <cstdio>
using namespace minimidi::calls;
using Word=std::uint16_t;
using Q=Queue<Word,Word,2>;
extern "C" Word changed(Word before,Word after) noexcept { return before ^ after; }
extern "C" bool touched(Word before,Word after,Word mask) noexcept {
    return (changed(before,after)&mask)!=0;
}
constexpr Bound<changed> bits{23,Path::block,1,3};
constexpr Bound<touched> check{23,Path::block,1,8};
constexpr auto whole=check.including(bits,1);
constexpr Bound<&Q::submit> offer{23,Path::service,Q::capacity,29};
static_assert(check.cycles==8 && whole.cycles==11 && whole.fits(23,Path::block,1,11));
static_assert(!whole.fits(23,Path::block,1,10) && !whole.fits(24,Path::block,1,11));
static_assert(offer.fits(23,Path::service,2,29) && !offer.fits(23,Path::service,3,29));
static_assert(!whole.including(offer,2).cycles && !whole.including(bits,1,0).cycles);
static_assert(!whole.including(bits,1,UINT64_MAX).including(bits,1).cycles);

#ifndef DIRECT
Q requests;
Status enqueue(Word value,Q::Ticket& ticket) noexcept { return requests.submit(value,ticket); }
#ifndef OBJECT
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)
int main() {
    using S=Status;
    CHECK(touched(3,7,4) && !touched(3,7,2));
    Q::Ticket a,b,x,y,c;
    Word work{},reply=77;
    CHECK(enqueue(4,a)==S::accepted && enqueue(2,b)==S::accepted);
    CHECK(requests.start(work,x)==S::ok && work==4);
    CHECK(requests.start(work,y)==S::ok && work==2);
    CHECK(requests.finish(y,12)==S::ok && enqueue(8,c)==S::busy);
    CHECK(requests.poll(a,reply)==S::pending && reply==77);
    CHECK(requests.poll(b,reply)==S::ok && reply==12);
    CHECK(enqueue(8,c)==S::accepted && requests.fail(y)==S::stale);
    CHECK(requests.fail(x)==S::ok && requests.poll(a,reply)==S::failed && reply==12);
    CHECK(requests.start(work,x)==S::ok && work==8);
    CHECK(requests.finish(x,18)==S::ok && requests.poll(c,reply)==S::ok && reply==18);
    std::printf("bound=%u reply=%u queue=%zu ticket=%zu\n",unsigned(whole.cycles),
                unsigned(reply),sizeof requests,sizeof a);
}
#endif
#endif
