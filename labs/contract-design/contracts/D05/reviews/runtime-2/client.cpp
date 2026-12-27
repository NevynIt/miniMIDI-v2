#include "D05/v2/contract.hpp"
using namespace minimidi::hal;
using Batch=Controls<2>;
Batch direct;
Status push(int x) { return direct.append(Kind::delta,3,x,31); }

#ifdef DUPLEX
#include "D02/final/contract.hpp"
using Pair=minimidi::Endpoint<Batch>;
Pair port(17);
Pair::Pair* resolve(minimidi::Session s) { return port.access(s); }
#ifndef OBJECT
#include <cstdio>
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)
template<class T> constexpr bool fits(unsigned budget) { return sizeof(T)<=budget; }
static_assert(fits<Batch>(32) && !fits<Pair>(32) && fits<Pair>(80));
int main() {
    CHECK(push(-7)==Status::ok && direct[0].x==-7);
    auto old=port.attach();
    auto io=resolve(old);
    CHECK(io && io->rx.append(Kind::touch,5,0,31,65535)==Status::ok);
    CHECK(io->rx.append(Kind::move,5,1,30)==Status::invalid);
    CHECK(io->rx.append(Kind::lift,5,1,31,65535)==Status::ok);
    CHECK(io->rx.append(Kind::axis,6,9,31)==Status::busy);
    CHECK(io->rx.size()==2 && io->rx[0].kind==Kind::touch && io->rx[1].kind==Kind::lift);
    CHECK(io->tx.append(Kind::microvolts,4,-1250)==Status::ok);
    std::printf("rx=%u y=%u tx=%d ",io->rx.size(),unsigned(io->rx[1].y),int(io->tx[0].x));
    io->tx.clear();
    CHECK(io->rx.size()==2 && port.detach(old));
    auto fresh=port.attach();
    auto next=resolve(fresh);
    CHECK(!resolve(old) && next && !next->rx.size() && !next->tx.size());
    std::printf("generation=%u sizes=%zu/%zu\n",unsigned(fresh.generation),sizeof direct,sizeof port);
    CHECK(port.detach(fresh));
}
#endif
#endif
