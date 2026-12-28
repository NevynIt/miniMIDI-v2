#include "contract.hpp"
#include <cstdio>
using namespace minimidi::native;
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)

struct Node { unsigned id; const Node* peer; bool ready=false; };
unsigned stops;
extern "C" Word prepareNode(void* p,const void*) noexcept {
    static_cast<Node*>(p)->ready=true;
    return 0;
}
extern "C" Word connectNode(void* p) noexcept {
    return static_cast<Node*>(p)->peer->ready ? 0 : 1;
}
extern "C" void stopNode(void* p) noexcept {
    auto& n=*static_cast<Node*>(p);
    stops=10*stops+n.id;
    n.ready=false;
}
int main() {
    constexpr Target target{1,1,1};
    alignas(64) Byte ram[2][2048]{};
    const Pool a{target,9,4096,2048,ram[0]}, b{target,9,6144,2048,ram[1]};
    const Byte prefix[]={1};
    const Image left{target,9,4096,64,prefix}, right{target,9,6144,64,prefix};
    CHECK(a.fits(left)==Error::ok && b.fits(right)==Error::ok && b.fits(left)==Error::target);
    Node provider{1,nullptr}, reader{2,&provider};
    const Instance first[]={{&provider,nullptr,prepareNode,stopNode}};
    const Instance second[]={{&reader,nullptr,prepareNode,stopNode,connectNode}};
    Slot x,y;
    CHECK(x.stage(a,left)==Error::ok && y.stage(b,right)==Error::ok);
    // Negative probe: staging the provider cannot satisfy connect.
    CHECK(y.activate(second)==Error::connect && !reader.ready && !provider.ready);
    x.stop();
    CHECK(stops==2 && !x.active() && !y.active());
    CHECK(x.stage(a,left)==Error::ok && y.stage(b,right)==Error::ok);
    CHECK(x.activate(first)==Error::ok && y.activate(second)==Error::ok);
    CHECK(x.active() && y.active());
    y.stop();
    CHECK(provider.ready && !reader.ready);
    x.stop();
    std::printf("stops=%u provider=%d reader=%d\n",stops,provider.ready,reader.ready);
    CHECK(stops==221 && !provider.ready);
}
