#include "contract.hpp"
#include <cstdio>

int main() {
    using namespace minimidi;
    Pcm cells[8];
    Track<Pcm,8,2> track;
    if (!track.prepare(cells, 7)) return 1;
    auto click = track.edit(1);
    if (!click) return 2;
    click->sample[31] = 30000;
    bool bounds = !track.edit(-7) && !track.read(3);
    if (!bounds || !track.advance(8)) return 3;
    auto monitor = track.read();
    auto recorder = track.read();
    if (!monitor || !recorder) return 4;
    std::printf("bounds=%d current=%d/%d\n", bounds, monitor->sample[31], recorder->sample[31]);
    if (monitor->sample[31]!=30000 || recorder->sample[31]!=30000 || !track.advance(9)) return 5;
    auto past = track.edit(-1);
    if (!past) return 6;
    past->add(31, 4000);
    monitor = track.read(-1);
    recorder = track.read(-1);
    if (!monitor || !recorder) return 7;
    std::printf("history=%d/%d\n", monitor->sample[31], recorder->sample[31]);
    if (monitor->sample[31]!=32767 || recorder->sample[31]!=32767) return 8;
    auto dma = track.borrow(-1);
    if (!dma.data || track.edit(-1) || !track.advance(13)) return 9;
    bool blocked = !track.advance(14);
    if (!blocked || track.current()!=13 || dma.data->sample[31]!=32767) return 10;
    if (!track.complete(dma.ticket,true) || !track.advance(14)) return 11;
    auto input = track.receive(2);
    if (!input.data || track.read(2)) return 12;
    bool stale = !track.complete(dma.ticket,true);
    std::printf("blocked=%d recycled=%d staleRejected=%d trackBytes=%zu\n",
                blocked,input.data->sample[31],stale,sizeof track);
    if (!stale || input.data->sample[31] || track.edit(2)) return 13;
    input.data->sample[31] = 99;
    return track.complete(input.ticket,false) && track.read(2) &&
           track.read(2)->sample[31]==0 ? 0 : 14;
}
