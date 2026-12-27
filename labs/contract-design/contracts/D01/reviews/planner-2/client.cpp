#include "contract.hpp"
#include <cstdio>

#define CHECK(test) do { if (!(test)) return __LINE__; } while (false)

int main() {
    using namespace minimidi;
    using Lane = Track<Pcm,8,3>;
    static_assert(Lane::future == 3 && Lane::history == 4);
    alignas(64) Pcm cells[Lane::slots];
    Lane lane;
    const Lane& cue = lane;
    const Lane& record = lane;
    bool invalid = lane.prepare(cells,last_block-2);
    CHECK(!invalid && lane.prepare(cells,6));
    auto hit = lane.edit(3);
    CHECK(hit);
    hit->sample[31] = 17000;
    bool range = !lane.edit(-5) && !lane.read(4);
    CHECK(range && lane.advance(9));
    int a = cue.read()->sample[31], b = record.read()->sample[31];
    CHECK(a == 17000 && b == a && lane.advance(10));
    lane.edit(-1)->add(31,20000);
    int c = cue.read(-1)->sample[31], d = record.read(-1)->sample[31];
    CHECK(c == 32767 && d == c);
    auto tx = lane.borrow(-1);
    CHECK(tx.data && !lane.edit(-1) && cue.read(-1) == tx.data);
    bool overlap = !lane.borrow(0).data && !lane.receive(1).data;
    CHECK(overlap && lane.advance(13));
    bool held = !lane.advance(14);
    CHECK(held && lane.current() == 13 && tx.data->sample[31] == c);
    CHECK(lane.complete(tx.ticket,true) && lane.advance(14));
    CHECK(cue.read(3)->sample[31] == 0);
    lane.edit(3)->sample[31] = 500;
    auto rx = lane.receive(3);
    CHECK(rx.data == &cells[1] && rx.data->sample[31] == 500);
    bool stale = !lane.complete(tx.ticket,true);
    CHECK(stale && !cue.read(3) && !lane.edit(3));
    *rx.data = Pcm{{-810}}; // simulated one-frame packet padded to a full window
    CHECK(lane.complete(rx.ticket,true) && lane.advance(17));
    int head = cue.read()->sample[0], tail = record.read()->sample[31];
    CHECK(head == -810 && tail == 0);
    auto failed = lane.receive(0);
    CHECK(failed.data && lane.complete(failed.ticket,false));
    int silence = cue.read()->sample[0];
    CHECK(silence == 0);
    std::printf("invalidAccepted=%d rangeRejected=%d click=%d/%d history=%d/%d\n"
                "overlapRejected=%d held=%d staleRejected=%d packet=%d,%d failed=%d\n",
                invalid,range,a,b,c,d,overlap,held,stale,head,tail,silence);
}
