#include "contract.hpp"
#include <initializer_list>
#include <cstdio>

using namespace minimidi;
#define CHECK(test) do { if (!(test)) { std::printf("failed line %d\n",__LINE__); return 1; } } while (false)

int main() {
    constexpr auto ok = Delivery::ok;
    // Two prepared local port numbers. Session and USB cable mapping stay at the edge.
    Endpoint<MidiWindow> keys(10), pedal(11);
    const auto k = keys.attach(), p = pedal.attach();
    auto* a = keys.access(k);
    auto* b = pedal.access(p);
    CHECK(a && b && !keys.access(p));
    constexpr Byte chord[] = {36,43,48,52,55,60,62,64,67,72};
    for (Byte note : chord) CHECK(a->rx.append(1,{0x90,note,96}) == ok);
    CHECK(a->rx.append(1,{0x90,60,0}) == ok); // preserved zero-velocity release
    CHECK(a->rx.append(1,{0x90,60,91}) == ok);
    CHECK(b->rx.append(2,{0xb0,64,127}) == ok);
    CHECK(b->rx.append(2,{0xc0,7,0}) == ok);
    CHECK(b->rx.append(2,{0xf8,0,0}) == ok);
    CHECK(b->rx.append(2,{0xf2,1,2}) == ok);
    CHECK(b->rx.append(2,{0xf0,0,0}) == Delivery::invalid);
    CHECK(b->rx.append(2,{0xc0,4,1}) == Delivery::invalid);

    MidiWindow mix{};
    CHECK(mix.merge(a->rx,b->rx)==ok);
    const MidiWindow& instrument = mix;
    const MidiWindow& recorder = mix;
    CHECK(instrument.size()==16 && instrument[9].message.a==72);
    CHECK(recorder[10].message.release() && recorder[10].message.status==0x90);
    CHECK(instrument[11].message.b==91 && recorder[12].port==2);
    CHECK(recorder[13].message.length()==2 && recorder[14].message.length()==1);
    CHECK(a->tx.select(mix,1)==ok && a->tx.size()==12);
    std::printf("chord %u merged %u velocities %u/%u routed %u\n",
                a->rx.size()-2,mix.size(),unsigned(mix[10].message.b),
                unsigned(mix[11].message.b),a->tx.size());

    // A prepared sequencer burst plus a second producer at offsets 0 and 31.
    MidiWindow burst{}, controls{};
    for (unsigned i=0;i<16;++i)
        for (Byte pitch : {Byte(44+i),Byte(48+i),Byte(51+i)})
            CHECK(burst.append(3,{0x91,pitch,84},2*i)==ok);
    CHECK(controls.append(4,{0xb1,74,63})==ok);
    CHECK(controls.append(4,{0x81,44,64},31)==ok);
    CHECK(controls.append(4,{0x91,44,70},31)==ok);
    CHECK(controls.append(4,{0xf8,0,0},32)==Delivery::invalid);
    CHECK(controls.append(4,{0xf8,0,0},30)==Delivery::unordered);
    CHECK(mix.merge(burst,controls)==ok && mix.room()==0);
    CHECK(mix[3].port==4 && mix[4].offset==2);
    CHECK(mix[49].message.release() && mix[50].message.b==70);
    const Message off{0x81,48,32};
    CHECK(mix.append(3,off,31)==Delivery::full);
    CHECK(controls.append(3,off,31)==ok);
    CHECK(mix.merge(burst,controls)==Delivery::full && mix.size()==51);
    CHECK(mix[50].message.b==70 && controls[3].message.release());
    // Reject this proposed merge before publishing. The same sink has
    // reserved a separate input for controls, including this release.
    const MidiWindow& aux = controls;
    CHECK(aux.size()==4 && aux[3].message.b==32);
    std::printf("burst %u full %u retained release %u\n",
                burst.size(),mix.size(),unsigned(aux[3].message.a));

    // Prepared R192-style scene chain, then seeded microtimed hits on a fresh timeline.
    for (bool rhythm : {false,true}) {
        alignas(64) MidiWindow cells[8];
        Track<MidiWindow,8,2> lane;
        CHECK(lane.prepare(cells,2998));
        const Byte port = rhythm ? 6 : 5;
        const Byte status = rhythm ? 0x99 : 0x90;
        CHECK(schedule(lane,95999,port,{status,50,0})==ok);
        CHECK(schedule(lane,96000,port,{status,55,96})==ok);
        CHECK(schedule(lane,96032,port,{status,55,96})==Delivery::unavailable);
        CHECK(lane.advance(3000));
        auto end = lane.read(-1);
        auto start = lane.read();
        CHECK(end && start && end->size()==1 && start->size()==1);
        CHECK((*end)[0].offset==31 && (*end)[0].message.release());
        CHECK((*start)[0].offset==0 && (*start)[0].message.b==96);
        CHECK(schedule(lane,95999,port,{status,50,0})==Delivery::unavailable);
        std::printf("%s chain %u/%u",rhythm?"Rhythm":"Tracks",
                    unsigned((*end)[0].offset),unsigned((*start)[0].offset));

        // Two prepared seed-1 traces from R192. An excluded step supplies no event.
        for (bool firstHit : {true,false}) {
            Track<MidiWindow,8,2> phrase;
            alignas(64) MidiWindow score[8];
            CHECK(phrase.prepare(score,62));
            if (firstHit) CHECK(schedule(phrase,2000,port,{status,50,96})==ok);
            auto first = phrase.read();
            CHECK(first && first->size()==unsigned(firstHit));
            if (firstHit) CHECK((*first)[0].offset==16);
            const unsigned accepted = first->size();
            CHECK(phrase.advance(562));
            CHECK(schedule(phrase,18000,port,{status,57,96})==ok);
            auto follow = phrase.read();
            CHECK(follow && follow->size()==1 && (*follow)[0].offset==16);
            std::printf(" seed first %u",accepted);
        }
        // Original R200 hit frames. A repeated hit and a flip share offset 24 in different blocks.
        alignas(64) MidiWindow hits[8];
        Track<MidiWindow,8,2> loop;
        CHECK(loop.prepare(hits));
        CHECK(schedule(loop,0,port,{status,36,90})==ok);
        CHECK(loop.advance(92) && schedule(loop,3000,port,{status,36,90})==ok);
        auto hit = loop.read(1);
        CHECK(hit && hit->size()==1 && (*hit)[0].offset==24);
        CHECK(loop.advance(217) && schedule(loop,7000,port,{status,38,90})==ok);
        CHECK(loop.advance(218));
        auto flip = loop.read();
        CHECK(flip && flip->size()==1 && (*flip)[0].offset==24);
        std::printf(" flip offset %u\n",unsigned((*flip)[0].offset));
    }

    // Serialized mock CDC edges. RX and TX can both hold data at once.
    Endpoint<ByteStream> console(12);
    auto old = console.attach();
    auto* link = console.access(old);
    const Byte cmd[]={'G','O','\n'}, reply[]={'O','K',0,'\n'};
    Byte buf[64]{};
    CHECK(link && link->rx.write(cmd,sizeof cmd) && link->tx.write(reply,sizeof reply));
    CHECK(link->rx.read(buf,3) && buf[0]=='G' && buf[2]=='\n');
    CHECK(link->tx.read(buf,4) && buf[1]=='K' && buf[2]==0);
    CHECK(link->rx.write(buf,64) && !link->rx.write(cmd,3));
    CHECK(link->rx.read(buf,64) && buf[0]=='O' && buf[3]=='\n');
    CHECK(link->tx.write(reply,4));
    CHECK(console.detach(old) && keys.detach(k));
    auto fresh = console.attach();
    auto* next = console.access(fresh);
    CHECK(next && !next->tx.size() && !console.access(old) && !console.detach(old));
    CHECK(!keys.access(k) && pedal.access(p)==b && b->rx.size()==4);
    std::printf("reply %c%c session %u -> %u pending %u other port %u\n",
                buf[0],buf[1],unsigned(old.generation),unsigned(fresh.generation),
                next->tx.size(),b->rx.size());
}
