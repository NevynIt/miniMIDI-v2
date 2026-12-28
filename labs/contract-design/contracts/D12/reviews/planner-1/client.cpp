#include "D12/v1/contract.hpp"
#include <cassert>
#include <cstdio>

using namespace minimidi::distributed;
constexpr Reservation laneA[]{{0,2,1}}, laneB[]{{0,2,2}};
constexpr Reservation conflict[]{{0,2,1},{1,2,1}};
static_assert(fits(3,laneA) && fits(3,laneB) && !fits(3,conflict));

template<unsigned N,unsigned Slots>
void probe(Grant g,Id lead) {
    Route a{g,0,lead}, corrected{g,1,lead};
    Sender<N> producer(a);
    Payload<N> value{}, out{};
    value.bytes[0]=91;
    Packet<N> packet{};
    assert(producer.send(g.first,value,packet));
    Receiver<N,Slots> ambiguous({g,laneB[0].channel,lead},g.first);
    assert(ambiguous.receive(packet)==Result::ok); // no lane in packet
    Receiver<N,Slots> distinct(corrected,g.first);
    assert(distinct.receive(packet)==Result::stale);
    Sender<N> other(corrected);
    value.bytes[0]=37;
    assert(other.send(g.first,value,packet));
    assert(distinct.receive(packet)==Result::ok);
    for (Id i=0;i<lead;++i)
        assert(distinct.take(g.first+i,out)==Result::gap && out.bytes[0]==0);
    assert(distinct.take(g.first+lead,out)==Result::ok && out.bytes[0]==37);
    std::printf("N=%u slots=%u packet=%zu receiver=%zu\n",
                N,Slots,sizeof(packet),sizeof(distinct));
}

int main() {
    Worker worker(2);
    Ticket ticket{};
    Grant g{};
    assert(worker.select(1,7,128,ticket));
    assert(worker.wrote(ticket,0,128) && worker.ready(ticket));
    assert(!worker.start(ticket,65,g) && worker.start(ticket,96,g));
    probe<8,2>(g,1);
    probe<64,4>(g,2);
    assert(worker.isolate(ticket));
}
