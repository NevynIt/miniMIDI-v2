#include "contract.hpp"
using namespace minimidi::calls;

unsigned half(unsigned x) noexcept { return x>>1; }
unsigned quarter(unsigned x) noexcept { return half(half(x)); }
constexpr Bound<&half> leaf{9,Path::block,1,4};
constexpr Bound<&quarter> parent{9,Path::block,1,2};
constexpr auto total=parent.including(leaf,1,2);
static_assert(total.fits(9,Path::block,1,10) && !total.fits(9,Path::block,1,9));
static_assert(parent.cycles==2 && !parent.including(leaf,1,UINT64_MAX).cycles);
using Pool=Queue<std::uint16_t,std::uint32_t,2>;
constexpr Bound<&Pool::submit> offer{9,Path::service,2,23};
static_assert(offer.fits(9,Path::service,2,23) && !offer.fits(9,Path::service,3,23));
static_assert(!parent.including(offer,2).cycles && !offer.fits(8,Path::service,2,23));

#ifdef ENABLE
Pool pool;
Status sendItem(std::uint16_t id,Pool::Ticket& t) noexcept { return pool.submit(id,t); }
#ifndef OBJECT
#include <cstdio>
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)
int main() {
    Pool::Ticket a,b,x,y,z;
    std::uint16_t id{};
    std::uint32_t reply=88;
    CHECK(sendItem(32,a)==Status::accepted && sendItem(44,b)==Status::accepted);
    CHECK(pool.start(id,x)==Status::ok && id==32);
    CHECK(pool.start(id,y)==Status::ok && id==44);
    CHECK(pool.finish(y,quarter(id))==Status::ok && sendItem(48,z)==Status::busy);
    CHECK(pool.poll(a,reply)==Status::pending && reply==88);
    CHECK(pool.poll(b,reply)==Status::ok && reply==11);
    CHECK(sendItem(48,z)==Status::accepted && pool.start(id,b)==Status::ok && id==48);
    CHECK(pool.finish(y,0)==Status::stale && pool.fail(x)==Status::ok);
    CHECK(pool.poll(a,reply)==Status::failed && reply==11);
    CHECK(pool.finish(b,quarter(id))==Status::ok && pool.poll(z,reply)==Status::ok);
    std::printf("budget=%u recovered=%u pool=%zu ticket=%zu\n",unsigned(total.cycles),
                unsigned(reply),sizeof pool,sizeof a);
    CHECK(reply==12);
}
#endif
#endif
