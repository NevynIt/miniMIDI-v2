#include "contract.hpp"
using namespace minimidi;
using namespace minimidi::processing;

namespace {
constexpr unsigned step=5760, frames=16*step;
Sample planes[2*frames];
constexpr Tables wave=tuned({{
    0,999,1959,2845,3620,4257,4730,5022,
    5120,5022,4730,4257,3620,2845,1959,999,
    0,-999,-1959,-2845,-3620,-4257,-4730,-5022,
    -5120,-5022,-4730,-4257,-3620,-2845,-1959,-999}});
constexpr Byte chords[][3]={{60,64,67},{57,60,64},{53,57,60},{55,59,62}};
constexpr Byte melody[]={76,79,72,76,69,72,74,71};

template<unsigned N>
Sample* bar(bool lead) {
    Job<Synth<N>> keys;
    Job<Synth<1>> solo;
    if (keys.prepare({&wave,1,0})!=Result::ok ||
        solo.prepare({&wave,2,0})!=Result::ok) return nullptr;

    for (unsigned frame=0;frame<frames;frame+=32) {
        const unsigned tick=frame/step;
        const auto& notes=chords[tick/4];
        MidiWindow events{};
        // Roll three notes, then lift all keys before the next beat.
        if (frame%step==0 && tick%4<3 &&
            events.append(1,{0x90,notes[tick%4],96})!=Delivery::ok) return nullptr;
        if ((frame+32)%(4*step)==0)
            for (Byte key:notes)
                if (events.append(1,{0x80,key,0},24)!=Delivery::ok) return nullptr;
        if (lead && frame%(2*step)==0 &&
            events.append(2,{0x90,melody[tick/2],58})!=Delivery::ok) return nullptr;
        if (lead && (frame+32)%(2*step)==step &&
            events.append(2,{0x80,melody[tick/2],0},24)!=Delivery::ok) return nullptr;

        Pcm chord{}, line{};
        if (keys.pb(frame/32,{&events,&chord})!=Result::ok ||
            solo.pb(frame/32,{&events,&line})!=Result::ok) return nullptr;
        for (unsigned i=0;i<32;++i) {
            planes[frame+i]=chord.sample[i];
            planes[frames+frame+i]=line.sample[i];
        }
    }
    keys.stop();
    solo.stop();
    return planes;
}
}
extern "C" Sample* render(unsigned voices,unsigned lead) {
    if (lead>1) return nullptr;
    switch (voices) {
        case 1:return bar<1>(lead);
        case 2:return bar<2>(lead);
        case 3:return bar<3>(lead);
        default:return nullptr;
    }
}
