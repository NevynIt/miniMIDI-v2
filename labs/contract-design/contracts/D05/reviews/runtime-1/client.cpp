#include "contract.hpp"
using namespace minimidi::hal;

using Strip=Pixels<9,2,Format::mono,4>;
Strip strip;
bool mark(unsigned x) { return strip.put(x,1,1,0,0); }

#ifdef RANGE
using Capture=Lane<std::int16_t>;
template<class L> constexpr bool admits(unsigned bytes,unsigned budget) {
    constexpr minimidi::calls::Bound<&L::submit> cost{7,minimidi::calls::Path::service,1,20};
    return std::uint64_t(bytes)+sizeof(L)+2*sizeof(typename L::Ticket)<=budget &&
           cost.fits(7,minimidi::calls::Path::service,1,20);
}
static_assert(admits<Capture>(2048,2200) && !admits<Capture>(2048,2048));
static_assert(admits<Output>(8,160) && !admits<Output>(8,8));
alignas(64) std::int16_t samples[1024];
constexpr auto end=UINT64_MAX-1;
Capture capture(samples,end);
Status offer(std::uint64_t offset,Capture::Ticket& t) {
    return capture.submit(offset,sizeof samples,t);
}
#ifndef OBJECT
#include <cstdio>
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)
int main() {
    CHECK(mark(8) && !mark(9) && strip.bytes[5]==128 && !strip.bytes[6]);
    Output tile(strip.bytes,sizeof strip.bytes);
    Output::Ticket tileId, sent;
    Output::Request tx{};
    CHECK(tile.submit(0,8,tileId)==Status::accepted && tile.start(tx,sent)==Status::ok);
    CHECK(tx.data==strip.bytes && tx.bytes==8);
    Capture::Ticket a,b,x,y;
    Capture::Request rx{};
    Capture::Ready view{};
    CHECK(offer(end-2046,a)==Status::invalid && offer(1,a)==Status::invalid);
    CHECK(offer(end-2048,a)==Status::accepted && capture.start(rx,x)==Status::ok);
    CHECK(rx.data==samples && rx.offset==end-2048 && rx.bytes==2048);
    CHECK(capture.poll(a,view)==Status::pending && !view.data);
    rx.data[0]=42;
    CHECK(capture.finish(x,2046)==Status::ok && offer(0,b)==Status::busy);
    CHECK(capture.poll(a,view)==Status::failed && !view.data && !view.bytes);
    CHECK(offer(0,b)==Status::accepted && capture.start(rx,y)==Status::ok);
    CHECK(capture.finish(x,2048)==Status::stale);
    for (unsigned i=0;i<1024;++i) rx.data[i]=std::int16_t(i);
    CHECK(capture.finish(y,2048)==Status::ok && capture.poll(b,view)==Status::ok);
    CHECK(view.data==samples && view.bytes==2048 && view.data[1023]==1023);
    Output::Ready ack{};
    CHECK(tile.finish(sent,8)==Status::ok && tile.poll(tileId,ack)==Status::ok);
    std::printf("tile=%u bytes=%u last=%d lane=%zu ticket=%zu\n",
        unsigned(ack.data[5]),unsigned(view.bytes),view.data[1023],sizeof capture,sizeof a);
}
#endif
#endif
