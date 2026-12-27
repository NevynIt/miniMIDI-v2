#include "D03R/v1/contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::processing;
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

// Probe one selected frame of a planar pair. No RR or voice state.
struct Tap {
    using Setup=Byte;
    struct Ports { const Pcm* left; const Pcm* right; Sample* observed; };
    static constexpr Work work{0,2,0,0,0,Entries::pb};
    static bool valid(Byte i) noexcept { return i<32; }
    Result process(Byte i,Block,const Ports& p) noexcept {
        if (!p.left || !p.right || !p.observed) return Result::invalid;
        *p.observed=p.left->sample[i]==p.right->sample[i];
        return Result::ok;
    }
};
// RR-only one-shot acknowledgement of an owner byte.
struct Ack {
    struct Setup { Byte* value; };
#ifdef BAD_RR
    static constexpr Work work{0,1,0,0,0,Entries::rr};
#else
    static constexpr Work work{0,0,0,0,0,Entries::rr};
#endif
    static bool valid(Setup s) noexcept { return s.value; }
    Result step(const Setup& s) noexcept {
        if (!*s.value) return Result::idle;
        *s.value=0;
        return Result::ok;
    }
};
using A=Job<Tap>;
using B=Job<Ack>;
MINIMIDI_JOB_V1(tap,A,pb)
MINIMIDI_JOB_V1(ack,B,rr)

// Partial offline fit check for a 48 kHz host with two PCM inputs.
template<class J>
constexpr bool fits(bool service, unsigned inputs) {
    return J::work.rate==48000 && J::work.audioIn<=inputs &&
           (service || J::work.entries==Entries::pb);
}
static_assert(fits<A>(true,2) && fits<B>(true,2));
static_assert(!fits<A>(true,1) && !fits<B>(false,2));

int main() {
    A a;
    B b;
    Byte flag=1;
    CHECK(a.prepare(32)==Result::invalid && b.prepare({nullptr})==Result::invalid);
    CHECK(a.prepare(31)==Result::ok && b.prepare({&flag})==Result::ok);
    Pcm l{},r{};
    r.sample[31]=77;
    Sample same=9;
    A::Ports ports{&l,&r,&same};
    CHECK(tap_pb(&a,0,&ports)==0 && same==0);
    CHECK(ack_rr(&b)==0 && !flag && b.rr()==Result::idle);
    tap_stop(&a);
    ack_stop(&b);
    CHECK(a.pb(1,ports)==Result::stopped && b.rr()==Result::stopped);
    Voices<3> v;
    CHECK(v.start(2) && v.start(0) && v.start(1) && v.vacant()==v.none);
    auto victim=v.oldest([](Count i){return i!=2;});
    CHECK(victim==0 && v.start(victim) && v.rank(0)==3 && v.rank(2)==1);
    CHECK(!v.finish(v.none) && v.finish(2) && v.vacant()==2 && v.rank(1)==1);
    std::printf("same=%d flag=%d victim=%d vacant=%d PB=%zu RR=%zu ranks=%zu work=%zu\n",
                same,flag,victim,v.vacant(),sizeof a,sizeof b,sizeof v,sizeof(Work));
}
