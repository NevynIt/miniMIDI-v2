#include "contract.hpp"
#include <initializer_list>
#include <cstdio>
using namespace minimidi;
#define CHECK(test) do { if (!(test)) return __LINE__; } while (false)

int main() {
    alignas(64) Pcm arena[8];
    Track<Pcm,8,2> song;
    CHECK(!song.prepare(arena,last_block));
    CHECK(song.prepare(arena,6));
    const auto& monitor = song;
    const auto& recorder = song;
    auto click = song.edit(2);
    CHECK(click && click == &arena[0]);
    click->sample[11] = 12000;
    const bool range = !song.edit(-6) && !song.read(3);
    CHECK(range && song.advance(7) && song.advance(8));
    CHECK(monitor.read() && recorder.read());
    const int heard = monitor.read()->sample[11];
    CHECK(heard == 12000 && recorder.read()->sample[11] == heard);
    CHECK(song.advance(9));
    auto tail = song.edit(-1);
    CHECK(tail);
    tail->sample[11] = -7000;
    tail->add(11,1000);
    const int a = monitor.read(-1)->sample[11];
    const int b = recorder.read(-1)->sample[11];
    std::printf("click %d history %d %d range rejected %d\n",heard,a,b,range);
    CHECK(a == -6000 && b == a && monitor.read()->sample[11] == 0);

    // External output holds block 8 through its last legal history turn.
    auto tx = song.borrow(-1);
    CHECK(tx.data && song.advance(13) && !song.edit(-5));
    const bool blocked = !song.advance(14);
    CHECK(blocked && song.current()==13 && tx.data->sample[11]==a);
    CHECK(song.complete(tx.ticket,true) && song.advance(14));
    CHECK(song.read(2)==&arena[0]);
    const int wrapped = song.read(2)->sample[11];
    auto rx = song.receive(2);
    CHECK(rx.data && !song.read(2));
    rx.data->sample[11] = 9000; // simulated input
    const bool stale = !song.complete(tx.ticket,true);
    CHECK(stale && !song.read(2) && song.complete(rx.ticket,true));
    CHECK(wrapped==0 && song.advance(16) && song.read()->sample[11]==9000);
    std::printf("reuse blocked %d recycled %d stale rejected %d input %d\n",
                blocked,wrapped,stale,song.read()->sample[11]);
    CHECK(song.advance(24) && !song.advance(23) && song.read()->sample[11]==0);

    // Tracks and Rhythm use the same prepared sample lifetime.
    for (auto profile : {"Tracks","Rhythm"}) {
        alignas(64) Pcm samples[8];
        Track<Pcm,8,2> bank;
        CHECK(bank.prepare(samples));
        bank.edit()->sample[0]=4000;
        auto sustained = bank.borrow(0);
        CHECK(sustained.data && !bank.edit(0));
        bank.edit(1)->sample[0]=8000;
        const auto* replacement = bank.read(1);
        CHECK(sustained.data->sample[0]==4000 && replacement->sample[0]==8000);
        std::printf("%s pinned %d flip %d\n",profile,sustained.data->sample[0],
                    replacement->sample[0]);
        CHECK(bank.complete(sustained.ticket,true) && bank.edit(0));
        auto missing = bank.receive(1);
        CHECK(missing.data && bank.complete(missing.ticket,false));
        CHECK(bank.read(1)->sample[0]==0);
    }
}
