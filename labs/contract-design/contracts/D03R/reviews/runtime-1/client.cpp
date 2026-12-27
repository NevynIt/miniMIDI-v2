#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::processing;

struct Edge {
    struct Setup {};
    struct Ports { const Pcm* input; Sample* last; };
    static constexpr Work work{0,1,0,0,0,Entries::pb};
    static bool valid(Setup) noexcept { return true; }
    Result process(const Setup&,Block,const Ports& p) noexcept {
        if (!p.input || !p.last) return Result::invalid;
        *p.last=p.input->sample[31];
        return Result::ok;
    }
};
struct Countdown {
    struct Setup { Byte turns; };
    static constexpr Work work{0,0,0,0,0,Entries::rr};
    static bool valid(Setup s) noexcept { return s.turns!=0; }
    Byte done{};
    Result step(const Setup& s) noexcept {
        if (done==s.turns) return Result::idle;
        ++done;
        return Result::ok;
    }
};
using A=Job<Edge>;
using B=Job<Countdown>;
MINIMIDI_JOB_V1(edge,A,pb)
MINIMIDI_JOB_V1(countdown,B,rr)
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)

int main() {
    A a;
    B b;
#ifdef REJECT
    return int(a.rr());
#endif
    CHECK(a.prepare({})==Result::ok && b.prepare({0})==Result::invalid);
    CHECK(b.rr()==Result::stopped && b.prepare({1})==Result::ok);
    Pcm pcm{};
    pcm.sample[31]=-73;
    Sample last=42;
    CHECK(a.pb(0,{nullptr,&last})==Result::invalid && last==42);
    Edge::Ports p{&pcm,&last};
    CHECK(edge_pb(&a,0,&p)==0 && last==-73);
    CHECK(countdown_rr(&b)==0 && b.rr()==Result::idle);
    b.stop();
    CHECK(b.prepare({1})==Result::ok && b.rr()==Result::ok);
    Voices<3> v;
    CHECK(v.start(2) && v.start(1) && v.start(2) && !v.start(v.none));
    auto victim=v.oldest([](Count){return true;});
    CHECK(victim==1 && v.finish(victim) && v.rank(2)==1);
    std::printf("edge=%d victim=%u sizes=%zu/%zu/%zu\n",last,unsigned(victim),sizeof a,sizeof b,sizeof v);
    a.stop();
    b.stop();
}
