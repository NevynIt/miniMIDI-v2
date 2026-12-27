#include "D03R/v2/contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::processing;
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

// Report a changed owner byte at most once per service grant.
struct Watch {
    struct Setup { Byte* report; };
    struct Ports { Byte value; };
    static constexpr Work work{0,0,0,0,0,Entries::both};
    Byte pending{};
    static bool valid(const Setup& s) noexcept { return s.report; }
    Result process(const Setup&,Block,const Ports& p) noexcept {
        pending=p.value;
        return pending==255 ? Result::fault : Result::ok;
    }
    Result step(const Setup& s) noexcept {
        if (*s.report==pending) return Result::idle;
        *s.report=pending;
        return Result::ok;
    }
};
struct Retire {
    using Setup=Count*;
    static constexpr Work work{0,0,0,0,0,Entries::rr};
    static bool valid(Setup s) noexcept { return s; }
    Result step(Setup s) noexcept {
        if (!*s) return Result::idle;
        --*s;
        return Result::ok;
    }
};
using W=Job<Watch>;
using R=Job<Retire>;
MINIMIDI_JOB_V1(watch,W,both)
#ifdef MISMATCH
MINIMIDI_JOB_V1(retire,R,both)
#else
MINIMIDI_JOB_V1(retire,R,rr)
#endif

template<class J>
constexpr bool fits(bool blockGrant,bool serviceGrant) {
    constexpr auto e=J::work.entries;
    return J::work.rate==48000 && (blockGrant || e==Entries::rr)
        && (serviceGrant || e==Entries::pb);
}
static_assert(fits<W>(true,true) && fits<R>(true,true));
static_assert(!fits<W>(false,true) && fits<R>(false,true) && !fits<R>(true,false));

int main() {
    W w;
    R r;
    Byte report=0;
    Count left=1;
    CHECK(w.prepare({nullptr})==Result::invalid && w.prepare({&report})==Result::ok);
    CHECK(r.prepare(&left)==Result::ok);
    W::Ports p{23};
    CHECK(watch_pb(&w,0,&p)==0 && !report && watch_rr(&w)==0 && report==23);
    CHECK(w.pb(1,{255})==Result::fault && w.rr()==Result::stopped && report==23);
    CHECK(retire_rr(&r)==0 && !left && r.rr()==Result::idle);
    watch_stop(&w);
    CHECK(w.prepare({&report})==Result::ok && w.rr()==Result::ok && !report);
    std::printf("reset=%d left=%d both=%zu rr=%zu optional=%zu\n",
                report,left,sizeof w,sizeof r,sizeof(Voices<4>));
    w.stop();
    retire_stop(&r);
}
