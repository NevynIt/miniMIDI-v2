#include "D05/v2/contract.hpp"
#include "D02/final/contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::hal;
#define CHECK(test) do { if (!(test)) return __LINE__; } while (false)

using Pad=Endpoint<Controls<3>>;
using Wire=Endpoint<ByteStream>;
template<class E>
constexpr bool fits(unsigned bytes,unsigned sessions) {
    return sessions && sizeof(E)<=bytes/sessions;
}
static_assert(fits<Pad>(sizeof(Pad)*2,2) && fits<Wire>(sizeof(Wire)*2,2));
static_assert(!fits<Pad>(sizeof(Pad)*2-1,2) && !fits<Wire>(sizeof(Wire)*2-1,2));

int main() {
    Pad invalid(0),pad(21);
    Wire wire(22);
    CHECK(!invalid.attach().id);
    auto s=pad.attach(), line=wire.attach();
    auto io=pad.access(s);
    auto serial=wire.access(line);
    CHECK(io && serial && !pad.access(line));
    Byte data[]{0,42};
    CHECK(serial->rx.write(data,2));
    CHECK(io->rx.append(Kind::touch,5,12,30,65535)==Status::ok);
    CHECK(io->rx.append(Kind::move,5,0,31,65536)==Status::invalid);
    CHECK(io->rx.append(Kind::lift,5,12,30,65535)==Status::ok);
    CHECK(io->tx.append(Kind::microvolts,9,-500000,31)==Status::ok);
    CHECK(io->rx.size()==2 && io->rx[1].kind==Kind::lift && io->rx[0].y==65535);
    io->rx.clear();
    CHECK(io->tx.size()==1 && io->tx[0].x==-500000);
    io->tx.clear();
    CHECK(io->rx.append(Kind::axis,8,7)==Status::ok);
    CHECK(io->tx.append(Kind::delta,9,-2)==Status::ok);
    CHECK(pad.detach(s));
    auto next=pad.attach();
    auto fresh=pad.access(next);
    CHECK(fresh && !pad.access(s) && !fresh->rx.size() && !fresh->tx.size());
    Byte out[2]{};
    CHECK(serial->rx.read(out,2) && out[0]==0 && out[1]==42);
    std::printf("generation=%u/%u rx=%u tx=%u independent=%d window=%zu pad=%zu wire=%zu\n",
                unsigned(s.generation),unsigned(next.generation),fresh->rx.size(),fresh->tx.size(),
                out[1],sizeof(Controls<3>),sizeof pad,sizeof wire);
    CHECK(pad.detach(next) && wire.detach(line));
}
