#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::processing;

struct Tick {
    struct Setup { Byte limit; };
    static constexpr Work work{0,0,0,0,0,Entries::rr};
    static bool valid(const Setup& s) noexcept { return s.limit>0; }
    Byte count{};
    Result step(const Setup& s) noexcept {
        if (count==s.limit) return Result::idle;
        ++count;
        return Result::ok;
    }
};
struct Stamp : Tick {
    struct Ports { Pcm* dst; };
    static constexpr Work work{0,0,1,0,0,Entries::both};
    Result process(const Setup& s,Block,const Ports& p) noexcept {
        if (!p.dst) return Result::invalid;
        p.dst->sample[0]=count;
        if (count==s.limit) return Result::fault;
        for (auto& x:p.dst->sample) x=count;
        return Result::ok;
    }
};
using A=Job<Tick>;
using B=Job<Stamp>;
MINIMIDI_JOB_V1(tick,A,rr)
#ifdef REJECT
MINIMIDI_JOB_V1(stamp,B,pb)
#else
MINIMIDI_JOB_V1(stamp,B,both)
#endif
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)
int main() {
    A a;
    B b;
    CHECK(a.prepare({0})==Result::invalid && a.prepare({1})==Result::ok);
    CHECK(b.prepare({2})==Result::ok && stamp_rr(&b)==0);
    Pcm pcm{};
    Stamp::Ports ports{&pcm};
    CHECK(stamp_pb(&b,0,&ports)==0 && pcm.sample[31]==1);
    CHECK(b.rr()==Result::ok && b.pb(1,ports)==Result::fault);
    int partial=pcm.sample[0], untouched=pcm.sample[31];
    discard(pcm);
    CHECK(partial==2 && untouched==1 && !pcm.sample[0] && !pcm.sample[31]);
    CHECK(b.rr()==Result::stopped && tick_rr(&a)==0 && a.rr()==Result::idle);
    b.stop();
    CHECK(b.prepare({2})==Result::ok && b.pb(2,ports)==Result::ok);
    std::printf("partial=%d/%d reset=%d sizes=%zu/%zu\n",partial,untouched,pcm.sample[31],sizeof a,sizeof b);
    CHECK(!pcm.sample[31]);
    a.stop();
    b.stop();
}
