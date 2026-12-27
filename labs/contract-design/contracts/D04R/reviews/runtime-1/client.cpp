#include "contract.hpp"
#include <cstdio>
using namespace minimidi::calls;

unsigned low(unsigned v) noexcept { return v & 255u; }
unsigned pairLow(unsigned a,unsigned b) noexcept { return low(a)+low(b); }
constexpr Bound<&low> leaf{7,Path::block,1,3};
constexpr Bound<&pairLow> root{7,Path::block,2,5};
constexpr auto total=root.including(leaf,1,2);
static_assert(total.fits(7,Path::block,2,11) && !total.fits(7,Path::block,2,10));
static_assert(!root.including(leaf,1,UINT64_MAX).cycles);
static_assert(!total.fits(7,Path::block,UINT64_MAX,11));

#ifndef DIRECT_ONLY
struct Request { unsigned id=0; };
using Pool=Queue<Request,std::uint16_t,1>;
Pool pool;
constexpr Bound<&Pool::submit> offer{7,Path::service,Pool::capacity,19};
static_assert(offer.fits(7,Path::service,1,19) && !offer.fits(8,Path::service,1,19));
static_assert(!root.including(offer,1).cycles);
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)
int main() {
    Pool::Ticket a,echo,b;
    Request req{};
    std::uint16_t reply=77;
    CHECK(pool.submit({258},a)==Status::accepted);
    CHECK(pool.start(req,echo)==Status::ok && req.id==258);
    CHECK(pool.poll(a,reply)==Status::pending && reply==77);
    CHECK(pool.fail(echo)==Status::ok && pool.submit({3},b)==Status::busy);
    CHECK(pool.poll(a,reply)==Status::failed && reply==77);
    CHECK(pool.submit({3},b)==Status::accepted);
    CHECK(pool.start(req,echo)==Status::ok && req.id==3);
    CHECK(pool.finish(a,99)==Status::stale);
    CHECK(pool.finish(echo,12)==Status::ok && pool.poll(b,reply)==Status::ok);
    std::printf("sum=%u budget=%u reply=%u pool=%zu ticket=%zu\n",
                pairLow(258,259),unsigned(total.cycles),unsigned(reply),sizeof pool,sizeof a);
    CHECK(pairLow(258,259)==5 && reply==12 && pool.poll(b,reply)==Status::stale);
}
#endif
