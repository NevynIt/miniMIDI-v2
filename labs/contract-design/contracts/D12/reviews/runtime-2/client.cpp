#include "contract.hpp"
#include <cstdio>
using namespace minimidi::distributed;
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

constexpr Reservation lanes[]={{7,3,1},{8,3,2}};
static_assert(fits(3,lanes) && !fits(1,lanes));

template<unsigned N>
int probe() {
    Worker owner(3);
    Ticket ticket{};
    Grant grant{};
    CHECK(owner.select(6,2,16,ticket) && owner.wrote(ticket,0,16));
    CHECK(owner.ready(ticket) && owner.start(ticket,320,grant));
    Route a{grant,7,2}, b{grant,8,2};
    Sender<N> tx(a), other(b);
    Receiver<N,1> narrow(a,11);
    Receiver<N,2> wide(a,11), separate(b,11);
    Packet<N> p{},q{};
    Payload<N> value{},out{};
    value.bytes[N-1]=4;
    CHECK(tx.send(10,value,p));
    value.bytes[N-1]=5;
    CHECK(other.send(10,value,q));
    CHECK(wide.receive(q)==Result::stale && separate.receive(p)==Result::stale);
    CHECK(wide.receive(p)==Result::ok && narrow.receive(p)==Result::early);
    CHECK(separate.receive(q)==Result::ok);
    CHECK(narrow.take(11,out)==Result::gap && narrow.receive(p)==Result::ok);
    CHECK(wide.take(11,out)==Result::gap && wide.receive(p)==Result::duplicate);
    CHECK(separate.take(11,out)==Result::gap);
    CHECK(wide.take(12,out)==Result::ok && out.bytes[N-1]==4);
    CHECK(wide.receive(p)==Result::late && narrow.cursor()==12);
    CHECK(narrow.take(12,out)==Result::ok && out.bytes[N-1]==4);
    CHECK(separate.take(12,out)==Result::ok && out.bytes[N-1]==5);
    CHECK(owner.isolate(ticket));
    std::printf("N=%u fanout=4,4 separate=5 rx=%zu/%zu packet=%zu\n",
                N,sizeof(narrow),sizeof(wide),sizeof(p));
    return 0;
}
int main() {
    if (int result=probe<1>()) return result;
    return probe<64>();
}
