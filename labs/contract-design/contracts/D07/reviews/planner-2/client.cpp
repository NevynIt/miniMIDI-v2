#include "D07/v2/contract.hpp"
#include <cstdio>
using namespace minimidi::storage;
#define CHECK(test) do { if (!(test)) return __LINE__; } while (false)
using Stream=Window<std::int16_t,2,3,3>;
using Drain=Window<const std::uint8_t,4,2,2>;
template<class W>
constexpr bool fits(unsigned ram,unsigned transfer) {
    return sizeof(W)<=ram && W::batchBytes<=transfer;
}
static_assert(fits<Stream>(sizeof(Stream),12) && fits<Drain>(sizeof(Drain),12));
static_assert(!fits<Stream>(sizeof(Stream),8) && fits<Drain>(sizeof(Drain),8));

int main() {
    Stream bad(1,16,true), s(4,16,true);
    CHECK(bad.failed() && !s.failed());
    Stream::Request r{};
    Stream::Ticket t;
    const unsigned offsets[]{4,16,4,16};
    const unsigned sizes[]{12,4,12,4};
    const unsigned counts[]{3,4,7,5};
    unsigned initial=0;
    for (unsigned i=0;i<4;++i) {
        CHECK(s.start(r,t)==Status::ok && r.offset==offsets[i] && r.bytes==sizes[i]);
        for (unsigned j=0;j<r.bytes/2;++j) r.data[j]=std::int16_t(10*i+j);
        CHECK(s.finish(t,r.bytes)==Status::ok && s.ready()==counts[i]);
        if (i==2) {
            initial=s.ready();
            CHECK(s.start(r,t)==Status::idle);
            for (int j=0;j<3;++j) {
                auto p=s.front();
                CHECK(p && p[0]==2*j && p[1]==2*j+1);
                CHECK(s.advance());
            }
        }
    }
    const unsigned shifted=s.ready();
    CHECK(s.front()[0]==10 && s.advance() && s.front()[0]==20);
    s.close();
    CHECK(s.done());
    Drain sink(0,8);
    CHECK(sink.front());
    for (unsigned j=0;j<4;++j) sink.front()[j]=7;
    CHECK(sink.advance());
    sink.close();
    Drain::Request w{};
    Drain::Ticket u;
    CHECK(sink.start(w,u)==Status::ok && w.bytes==4);
    CHECK(sink.finish(u,3)==Status::failed && sink.failed() && !sink.done());
    CHECK(!sink.front() && !sink.pending());
    std::printf("nominal=%u primed=%u shifted=%u failed=%d source=%zu sink=%zu\n",
                Stream::capacity,initial,shifted,sink.failed(),sizeof s,sizeof sink);
}
