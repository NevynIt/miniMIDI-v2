#include "D07/v1/contract.hpp"
#include <cstdio>
using namespace minimidi::storage;
#define CHECK(test) do { if (!(test)) return __LINE__; } while (false)
using Byte=std::uint8_t;
using Source=Window<Byte,3,4,2>;
using Sink=Window<const Byte,3,2,2>;
template<class W>
constexpr bool fits(unsigned bytes,unsigned maxTransfer) {
    return sizeof(W)<=bytes && W::batchBytes<=maxTransfer;
}
static_assert(fits<Source>(sizeof(Source),12) && fits<Sink>(sizeof(Sink),12));
static_assert(!fits<Source>(sizeof(Source),6) && fits<Sink>(sizeof(Sink),6));

int main() {
    Source invalid(9,14),in(9,15,true);
    Sink out(24,18);
    CHECK(invalid.failed() && !in.failed() && !out.failed());
    Source::Request r{};
    Source::Ticket t;
    CHECK(in.start(r,t)==Status::ok && r.bytes==12 && r.offset==9);
    for (unsigned i=0;i<12;++i) r.data[i]=Byte(i+1);
    CHECK(in.finish(t,12)==Status::ok && in.start(r,t)==Status::ok);
    CHECK(r.offset==21 && r.bytes==3);
    r.data[0]=13; r.data[1]=14; r.data[2]=15;
    CHECK(in.finish(t,3)==Status::ok);
    auto primed=in.ready();
    CHECK(primed==5 && in.start(r,t)==Status::idle);
    Sink::Request w{};
    Sink::Ticket u;
    for (unsigned i=0;i<4;++i) {
        auto src=in.front();
        auto dst=out.front();
        CHECK(src && dst && src[0]==3*i+1);
        for (unsigned j=0;j<3;++j) dst[j]=src[j];
        CHECK(in.advance() && out.advance());
        if (i==1) CHECK(out.start(w,u)==Status::ok && w.offset==24);
    }
    CHECK(!out.ready() && !out.advance() && w.data[5]==6);
    CHECK(in.ready()==1 && in.start(r,t)==Status::ok && r.offset==9);
    CHECK(out.finish(u,6)==Status::ok && out.ready()==2);
    CHECK(out.start(w,u)==Status::ok && w.offset==30 && w.data[0]==7);
    CHECK(in.front()[2]==15 && in.advance() && !in.front());
    in.close();
    CHECK(!in.done() && in.pending());
    for (unsigned i=0;i<12;++i) r.data[i]=0;
    CHECK(in.finish(t,12)==Status::ok && in.done() && !in.ready());
    auto last=out.front();
    CHECK(last);
    last[0]=91; last[1]=92; last[2]=93;
    CHECK(out.advance());
    out.close();
    CHECK(!out.done() && out.finish(u,6)==Status::ok && !out.done());
    CHECK(out.start(w,u)==Status::ok && w.offset==36 && w.bytes==3 && w.data[2]==93);
    CHECK(out.finish(u,3)==Status::ok && out.done());
    using Mono=Window<std::int16_t,32,32,1>;
    using Double=Window<std::int16_t,32,32,2>;
    std::printf("tail=%u mono=%zu double=%zu ticket=%zu\n",
                unsigned(w.bytes),sizeof(Mono),sizeof(Double),sizeof(t));
    std::printf("primed=%u nominal=%u wrapped=%llu source=%zu sink=%zu revision=%zu\n",
        primed,Source::capacity,(unsigned long long)r.offset,sizeof in,sizeof out,sizeof(Revision<Byte>));
}
