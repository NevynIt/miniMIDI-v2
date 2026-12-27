#include "contract.hpp"
using namespace minimidi::native;

constexpr Target host{1,2,3};
constexpr Symbol a[]={{8,1}},b[]={{9,2}};
constexpr Import needsB[]={{{9,2},false}}, needsA[]={{{8,1},true}};
constexpr Module ordered[]={{host,Binding::direct,a,needsB},{host,Binding::context,b,needsA}};
constexpr Module reversed[]={ordered[1],ordered[0]};
static_assert(check(host,ordered)==Error::ok && check(host,reversed)==Error::order);

Word price(Word n) { return units(n); }
#if defined(LOADER) || !defined(OBJECT)
Slot slot;
Error start(Rows<Instance> rows) { return slot.activate(rows); }
#ifndef OBJECT
#include <cstdio>
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)
struct Context { unsigned id; bool live=false; };
unsigned retired;
extern "C" Word init(void* p,const void*) {
    static_cast<Context*>(p)->live=true;
    return 0;
}
extern "C" Word reject(void*) { return 1; }
extern "C" void drop(void* p) {
    auto& x=*static_cast<Context*>(p);
    retired=10*retired+x.id;
    x.live=false;
}
int main() {
    alignas(64) Byte ram[2048]{};
    const Byte prefix[]={7,8};
    constexpr Word base=UINT32_MAX-2047;
    const Pool pool{host,4,base,sizeof ram,ram};
    const Image image{host,4,base,65,prefix};
    auto bad=image;
    bad.resident=2049;
    ram[0]=ram[64]=ram[65]=99;
    CHECK(slot.stage(pool,bad)==Error::space && ram[0]==99);
    CHECK(slot.stage(pool,image)==Error::ok && ram[1]==8 && !ram[64] && ram[65]==99);
    Context x{1},y{2},z{3};
    const Instance rows[]={{&x,nullptr,init,drop},{&y,nullptr,init,drop,reject},{&z,nullptr,init,drop}};
    CHECK(start(rows)==Error::connect && !slot.active());
    CHECK(retired==321 && !x.live && !y.live && !z.live);
    const Pool replacement{host,5,base,sizeof ram,ram};
    auto library=image;
    library.plan=5;
    CHECK(slot.stage(replacement,library)==Error::ok && start({})==Error::ok);
    CHECK(slot.active() && slot.stage(pool,image)==Error::busy);
    slot.stop();
    std::printf("retired=%u padding=%u sizes=%zu/%zu\n",retired,unsigned(ram[65]),sizeof slot,sizeof(Instance));
    CHECK(!slot.active());
}
#endif
#endif
