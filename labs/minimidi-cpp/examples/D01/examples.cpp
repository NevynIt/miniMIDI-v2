#include <minimidi/windows.hpp>
#include <cstdio>
#include <initializer_list>
using namespace minimidi;
#define CHECK(test) do { if (!(test)) return __LINE__; } while (false)

// A monitor can consume any planar PCM port regardless of ring geometry.
static int listen(const Pcm& block) { return block.sample[11]; }

int main() {
    alignas(64) Pcm arena[8];
    Track<Pcm,8,2> song;
    static_assert(song.slots == 8 && song.future == 2 && song.history == 5);
    CHECK(!song.prepare(arena,last_block));
    CHECK(song.prepare(arena,6));
    const auto& monitor = song;
    const auto& recorder = song;
    auto click = song.edit(2);
    CHECK(click && click == &arena[0]);
    click->sample[11] = 12000;
    const bool range = !song.edit(-6) && !song.read(3);
    CHECK(range && song.advance(7) && song.advance(8));
    auto monitorTap = monitor.read();
    auto recordTap = recorder.read();
    CHECK(monitorTap && recordTap);
    const int heard = listen(*monitorTap);
    CHECK(heard == 12000 && listen(*recordTap) == heard);
    CHECK(song.advance(9));
    auto tail = song.edit(-1);
    CHECK(tail);
    tail->sample[11] = -7000;
    tail->add(11,1000);
    monitorTap = monitor.read(-1);
    recordTap = recorder.read(-1);
    CHECK(monitorTap && recordTap);
    const int a = listen(*monitorTap);
    const int b = listen(*recordTap);
    std::printf("click %d history %d %d range rejected %d\n",heard,a,b,range);
    auto current = monitor.read();
    CHECK(a == -6000 && b == a && current && listen(*current) == 0);

    // External output holds block 8 through its last legal history turn.
    auto tx = song.borrow(-1);
    CHECK(tx.data);
    const bool disjoint = !song.borrow(0).data;
    CHECK(disjoint && song.advance(13) && !song.edit(-5));
    const bool blocked = !song.advance(14);
    CHECK(blocked && song.current()==13 && listen(*tx.data)==a);
    CHECK(song.complete(tx.ticket,true) && song.advance(14));
    auto future = song.read(2);
    CHECK(future == &arena[0]);
    const int wrapped = listen(*future);
    auto rx = song.receive(2);
    CHECK(rx.data && !song.read(2));
    *rx.data = Pcm{}; // mock device supplies a full window
    rx.data->sample[11] = 9000;
    const bool stale = !song.complete(tx.ticket,true);
    CHECK(stale && !song.read(2) && song.complete(rx.ticket,true));
    CHECK(wrapped==0 && song.advance(16));
    current = song.read();
    CHECK(current && listen(*current)==9000);
    std::printf("disjoint rejected %d reuse blocked %d recycled %d stale rejected %d input %d\n",
                disjoint,blocked,wrapped,stale,listen(*current));

    // Mock adapter pads a two-frame packet over populated history.
    CHECK(song.advance(17));
    auto packet = song.receive(-1);
    CHECK(packet.data);
    *packet.data = Pcm{{600,-600}};
    CHECK(song.complete(packet.ticket,true));
    auto replaced = song.read(-1);
    CHECK(replaced && replaced->sample[0]==600 && replaced->sample[1]==-600);
    for (unsigned i=2; i<32; ++i) CHECK(replaced->sample[i]==0);
    std::printf("short input %d %d old tail %d\n",replaced->sample[0],
                replaced->sample[1],listen(*replaced));
    CHECK(song.advance(25) && !song.advance(24));
    auto empty = song.read(-1);
    CHECK(empty && empty->sample[0]==0);

    for (auto profile : {"Tracks","Rhythm"}) {
        alignas(64) Pcm samples[8];
        Track<Pcm,8,2> bank;
        CHECK(bank.prepare(samples));
        auto initial = bank.edit();
        CHECK(initial);
        initial->sample[0]=4000;
        auto sustained = bank.borrow(0);
        CHECK(sustained.data && !bank.edit(0));
        auto next = bank.edit(1);
        CHECK(next);
        next->sample[0]=8000;
        const auto* replacement = bank.read(1);
        CHECK(replacement && sustained.data->sample[0]==4000 && replacement->sample[0]==8000);
        std::printf("%s pinned %d flip %d\n",profile,sustained.data->sample[0],
                    replacement->sample[0]);
        CHECK(bank.complete(sustained.ticket,true) && bank.edit(0));
        auto missing = bank.receive(1);
        CHECK(missing.data && bank.complete(missing.ticket,false));
        auto silent = bank.read(1);
        CHECK(silent && silent->sample[0]==0);
    }
}
