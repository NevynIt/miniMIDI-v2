#include "contract.hpp"
#include <cstdio>
using namespace minimidi::storage;
using In=Window<std::int16_t,3,2,2>;
using Out=Window<const std::int16_t,3,2,2>;
bool consume(In& w) { return w.advance(); }
#if defined(SINK) || !defined(OBJECT)
bool commit(Out& w) { return w.advance(); }
#endif
#ifndef OBJECT
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)
int main() {
    In src(10,18,true);
    Out dst(30,30);
    Out invalid(30,30,true);
    CHECK(!src.failed() && !dst.failed() && invalid.failed());
    In::Ticket a,b;
    In::Request r{};
    CHECK(src.start(r,a)==Status::ok && r.bytes==12 && r.offset==10);
    for (int i=0;i<6;++i) r.data[i]=i+1;
    CHECK(src.finish(a,12)==Status::ok && src.start(r,b)==Status::ok);
    CHECK(r.offset==22 && r.bytes==6);
    for (int i=0;i<3;++i) r.data[i]=i+7;
    CHECK(src.finish(b,6)==Status::ok && src.ready()==3);
    Out::Request wr{};
    Out::Ticket t;
    for (int i=0;i<3;++i) {
        auto in=src.front();
        auto out=dst.front();
        CHECK(in && out);
        for (int j=0;j<3;++j) out[j]=in[j];
        CHECK(consume(src) && commit(dst));
        if (i==1) CHECK(dst.start(wr,t)==Status::ok && wr.bytes==12);
    }
    CHECK(dst.finish(t,12)==Status::ok && dst.ready()==2);
    dst.close();
    CHECK(dst.start(wr,t)==Status::ok && wr.bytes==6 && wr.offset==42);
    int last=wr.data[2];
    CHECK(last==9 && dst.finish(t,6)==Status::ok && dst.done());
    CHECK(src.start(r,b)==Status::ok && r.offset==10);
    CHECK(src.finish(a,12)==Status::stale && src.pending());
    CHECK(src.finish(b,10)==Status::failed && src.failed() && !src.front());
    In retry(10,6);
    CHECK(retry.start(r,b)==Status::ok);
    for (int i=0;i<3;++i) r.data[i]=17;
    CHECK(retry.finish(b,6)==Status::ok && retry.front() && retry.front()[0]==17);
    std::printf("last=%d retry=%d sizes=%zu/%zu\n",last,retry.front()[0],sizeof src,sizeof dst);
    CHECK(consume(retry) && retry.done());
}
#endif
