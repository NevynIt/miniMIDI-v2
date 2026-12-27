#include "contract.hpp"
using namespace minimidi;
using namespace minimidi::distributed;

#ifdef WIDTH
using Rx = Receiver<WIDTH,4>;
Rx rx({{{1,0,1,1},0},0,2},0);
Result ingest(const Packet<WIDTH>& p) { return rx.receive(p); }
Result closeBlock(Block b,Payload<WIDTH>& out) { return rx.take(b,out); }
#elif defined(EMPTY)
unsigned baseline(unsigned x) { return x; }
#else
#include <cstdio>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

constexpr Reservation pair[]={{0,0,1},{1,0,6}};
static_assert(fits(7,pair) && !fits(3,pair));

template<unsigned N,unsigned S>
int run(Id channel) {
    Worker w(0);
    Ticket old{}, fresh{};
    Grant g{};
    CHECK(w.select(8,4,3,old) && w.wrote(old,0,2));
    CHECK(!w.ready(old) && w.isolate(old));
    CHECK(w.select(8,4,3,fresh) && !w.wrote(old,2,1));
    CHECK(w.wrote(fresh,0,3) && w.ready(fresh));
    constexpr Block end=last_block;
    CHECK(w.start(fresh,(end-3)*32,g));
    const Route route{g,channel,2};
    Sender<N> tx(route);
    Receiver<N,S> rx(route,end-2);
    Packet<N> p{},q{};
    Payload<N> value{},out{};
    value.bytes[N-1]=7;
    CHECK(tx.send(end-3,value,p));
    value.bytes[N-1]=9;
    CHECK(tx.send(end-2,value,q));
    CHECK(!tx.send(end-1,value,p) && p.value.bytes[N-1]==7);
    auto stale=q;
    stale.ticket=old;
    CHECK(rx.receive(stale)==Result::stale);
    CHECK(rx.receive(q)==(S==2 ? Result::early : Result::ok));
    CHECK(rx.receive(p)==Result::ok);
    out=value;
    CHECK(rx.take(end-2,out)==Result::gap && !out.bytes[N-1]);
    CHECK(rx.receive(q)==(S==2 ? Result::ok : Result::duplicate));
    CHECK(rx.take(end-1,out)==Result::ok && out.bytes[N-1]==7);
    CHECK(rx.take(end,out)==Result::ok && out.bytes[N-1]==9);
    CHECK(rx.take(end+1,out)==Result::invalid && out.bytes[N-1]==9);
    CHECK(rx.cursor()==end+1 && rx.receive(q)==Result::invalid);
    CHECK(w.isolate(fresh));
    std::printf("%u/%u rx=%zu tx=%zu packet=%zu gap,7,9,closed\n",
                N,S,sizeof(rx),sizeof(tx),sizeof(q));
    return 0;
}
int main() {
    if (int result=run<3,2>(0)) return result;
    return run<64,4>(1);
}
#endif
