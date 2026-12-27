#include "contract.hpp"
#include <cstdio>

int main() {
    using namespace minimidi;
    using Lane = Track<Pcm,8,3>;
    static_assert(Lane::future == 3 && Lane::history == 4);
#ifdef __ARM_EABI__
    static_assert(sizeof(Lane) == 32);
#endif
    alignas(64) Pcm audio[Lane::slots];
    Lane lane;
    if (!lane.prepare(audio, 5)) return 1;
    auto cue = lane.edit(3);
    if (!cue) return 2;
    cue->sample[7] = -26000;
    bool range = !lane.edit(-5) && !lane.read(4);
    if (!range || !lane.advance(8)) return 3;
    auto listen = [&](int delta, int expected) {
        auto headphones = lane.read(delta);
        auto send = lane.read(delta);
        if (!headphones || !send) return false;
        int a = headphones->sample[7], b = send->sample[7];
        std::printf("tap %d %d\n", a, b);
        return a == expected && b == expected;
    };
    if (!listen(0,-26000) || !lane.advance(10)) return 4;
    auto echo = lane.edit(-2);
    if (!echo) return 5;
    echo->add(7,-8000);
    if (!listen(-2,-32768)) return 6;
    auto tx = lane.borrow(-2);
    if (!tx.data || lane.edit(-2) || !lane.advance(12)) return 7;
    bool disjoint = !lane.receive(1).data;
    bool held = !lane.advance(13);
    if (!held || !disjoint || lane.current()!=12 || tx.data->sample[7]!=-32768) return 8;
    if (!lane.complete(tx.ticket,true) || !lane.advance(13) || !listen(3,0)) return 9;
    auto rx = lane.receive(3);
    if (!rx.data) return 10;
    rx.data->sample[7] = 123;
    bool stale = !lane.complete(tx.ticket,true);
    std::printf("rejected range=%d disjoint=%d reuse=%d stale=%d\n",range,disjoint,held,stale);
    if (!stale || lane.read(3) || !lane.complete(rx.ticket,false)) return 11;
    return listen(3,0) ? 0 : 12;
}
