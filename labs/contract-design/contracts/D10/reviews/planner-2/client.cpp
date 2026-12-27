#include "D10/v2/contract.hpp"
#include <cassert>
#include <cstdio>

using namespace minimidi::native;
constexpr Target host{1,2,3};
constexpr Symbol resource[]{{9,4}};
constexpr Import needs[]{{resource[0],true}};
constexpr Module base{host,Binding::direct,resource,{}};
constexpr Module client{host,Binding::context,{},needs};
constexpr Module ordered[]{base,client}, reversed[]{client,base};
static_assert(check(host,ordered)==Error::ok);
static_assert(check(host,reversed)==Error::order);

struct State {
    unsigned id;
    unsigned& trace;
    State* peer;
    bool ready=false, fail=false;
};
extern "C" Word start(void* p,const void* required) noexcept {
    if (required && !static_cast<const State*>(required)->ready) return 1;
    static_cast<State*>(p)->ready=true;
    return 0;
}
extern "C" Word joinPeer(void* p) noexcept {
    auto& x=*static_cast<State*>(p);
    return x.fail || !x.peer->ready;
}
extern "C" void finish(void* p) noexcept {
    auto& x=*static_cast<State*>(p);
    assert(x.ready);
    x.ready=false;
    x.trace=x.trace*10+x.id;
}

int main() {
    unsigned trace=0;
    State a{1,trace,nullptr}, b{2,trace,nullptr}, c{3,trace,&b};
    b.peer=&c;
    const Instance first[]{{&a,nullptr,start,finish}};
    const Instance second[]{{&b,&a,start,finish,joinPeer},{&c,&a,start,finish,joinPeer}};
    alignas(64) Byte ram[6144]{};
    const Byte prefix[]{1};
    const Pool pools[]{{host,7,0,2048,ram},{host,7,2048,4096,ram+2048}};
    const Image images[]{{host,7,0,128,prefix},{host,7,2048,2049,prefix}};
    Slot slots[2];
    for (unsigned attempt=0;attempt<2;++attempt) {
        trace=0;
        c.fail=attempt==0;
        for (unsigned i=0;i<2;++i) assert(pools[i].fits(images[i])==Error::ok);
        for (unsigned i=0;i<2;++i) assert(slots[i].stage(pools[i],images[i])==Error::ok);
        assert(slots[0].activate(first)==Error::ok);
        auto result=slots[1].activate(second);
        if (!attempt) {
            assert(result==Error::connect && !slots[1].active() && trace==32);
            assert(a.ready && !b.ready && !c.ready);
        } else {
            assert(result==Error::ok && slots[1].active() && trace==0);
            slots[1].stop();
        }
        slots[0].stop();
        assert(trace==321 && !a.ready && !b.ready && !c.ready);
    }
    std::printf("rollback=321 retire=%u slots=%zu rows=%zu\n",
                trace,sizeof(slots),sizeof(first)+sizeof(second));
}
