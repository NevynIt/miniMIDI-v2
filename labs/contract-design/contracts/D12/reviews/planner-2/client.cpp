#include "D12/v2/contract.hpp"
#include <cassert>
#include <cstdio>

using namespace minimidi::distributed;

int main() {
    constexpr Reservation lanes[]{{7,3,1},{8,3,2}};
    constexpr Reservation clash[]{{7,3,1},{7,3,2}};
    static_assert(fits(3,lanes) && !fits(3,clash));
    Worker worker(3);
    Ticket ticket{};
    Grant grant{};
    assert(worker.select(9,4,16,ticket) && worker.wrote(ticket,0,16));
    assert(worker.ready(ticket) && worker.start(ticket,320,grant));
    Packet<12> saved{};
    {
        Route stream{grant,7,2}, sibling{grant,8,2};
        Sender<12> sender(stream), other(sibling);
        Receiver<12,4> wide(stream,10);
        Receiver<12,2> narrow(stream,10);
        Packet<12> wrong{};
        assert(other.send(10,{{99}},wrong));
        assert(sender.send(10,{{23}},saved));
        assert(wide.receive(wrong)==Result::stale);
        assert(wide.receive(saved)==Result::ok);
        assert(narrow.receive(saved)==Result::early);
        Payload<12> x{}, y{};
        assert(narrow.take(10,y)==Result::gap);
        assert(narrow.receive(saved)==Result::ok);
        assert(wide.receive(saved)==Result::duplicate);
        assert(wide.take(10,x)==Result::gap);
        assert(wide.take(11,x)==Result::gap && narrow.take(11,y)==Result::gap);
        assert(wide.take(12,x)==Result::ok && narrow.take(12,y)==Result::ok);
        assert(x.bytes[0]==23 && y.bytes[0]==23);
        assert(sender.send(20,{{42}},saved));
        assert(worker.isolate(ticket));
        std::printf("packet=%zu receivers=%zu/%zu value=%u\n",
                    sizeof(saved),sizeof(wide),sizeof(narrow),unsigned(x.bytes[0]));
    }
    assert(worker.select(9,4,16,ticket) && worker.wrote(ticket,0,16));
    assert(worker.ready(ticket) && worker.start(ticket,640,grant));
    Receiver<12,4> fresh({grant,7,2},20);
    assert(fresh.receive(saved)==Result::stale);
    assert(worker.isolate(ticket));
}
