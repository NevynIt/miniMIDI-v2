#include "D10/v1/contract.hpp"
#include <cassert>
#include <cstdio>

using namespace minimidi::native;
constexpr Target host{1,2,3};
constexpr Symbol left[]{{1,7}}, right[]{{2,8}};
constexpr Import needsRight[]{{right[0]}}, needsLeft[]{{left[0]}};
constexpr Module pair[]{
    {host,Binding::direct,left,needsRight},
    {host,Binding::context,right,needsLeft}
};
static_assert(check(host,pair)==Error::ok);
static_assert(check(host,{pair,1})==Error::missing);

struct State { State* peer; bool ready; };
extern "C" Word prepare(void* p,const void*) noexcept {
    static_cast<State*>(p)->ready=true;
    return 0;
}
extern "C" Word connectPeer(void* p) noexcept {
    return static_cast<State*>(p)->peer->ready ? 0 : 1;
}
extern "C" void retire(void* p) noexcept {
    static_cast<State*>(p)->ready=false;
}

int main() {
    State a{}, b{&a,false};
    a.peer=&b;
    Instance rows[]{{&a,nullptr,prepare,retire,connectPeer},
                    {&b,nullptr,prepare,retire,connectPeer}};
    alignas(64) Byte ram[4096]{};
    const Byte prefix[]{42};
    for (Word i=0;i<2;++i) {
        Slot slots[2];
        for (Word j=0;j<2;++j) {
            Word base=0x20000000+2048*j;
            Pool pool{host,1,base,2048,ram+2048*j};
            Image image{host,1,base,2048,prefix};
            assert(slots[j].stage(pool,image)==Error::ok);
        }
        assert(slots[i].activate({rows+i,1})==Error::connect);
        assert(!a.ready && !b.ready);
        slots[1-i].stop();
    }
    Slot joined;
    Image image{host,2,0x20000000,2049,prefix};
    Pool pool{host,2,image.base,4095,ram};
    assert(joined.stage(pool,image)==Error::space);
    pool.bytes=sizeof ram;
    assert(joined.stage(pool,image)==Error::ok && ram[2048]==0);
    assert(joined.activate(rows)==Error::ok && a.ready && b.ready);
    joined.stop();
    assert(!a.ready && !b.ready);
    std::printf("split=connect,connect joined=ok slot=%zu row=%zu state=%zu\n",
                sizeof(Slot),sizeof(Instance),sizeof(State));
}
