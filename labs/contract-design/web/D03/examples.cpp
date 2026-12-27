#include "contract.hpp"
#include <cstdio>

using namespace minimidi;
using namespace minimidi::processing;
using Trio = Job<Synth<3>>;
MINIMIDI_JOB_V1(trio, Trio)

#ifdef D03_REAL
using Level = Gain<Floating<D03_REAL>>;
#else
using Level = Gain<>;
#endif

#define CHECK(test) do { if (!(test)) { std::printf("failed line %d\n",__LINE__); return 1; } } while (false)

int main() {
    constexpr auto ok=Result::ok;
    constexpr auto sent=Delivery::ok;
    constexpr Byte c=note<Pitch::C,4>(), e=note<Pitch::E,4>(), g=note<Pitch::G,4>();
    static_assert(Trio::work.frames==32 && Trio::work.maxEvents()==51);
    // Prepared square wave. One 16-bit phase turn per period at 48 kHz.
    static constexpr Tables table=tuned({{
        4096,4096,4096,4096,4096,4096,4096,4096,
        4096,4096,4096,4096,4096,4096,4096,4096,
        -4096,-4096,-4096,-4096,-4096,-4096,-4096,-4096,
        -4096,-4096,-4096,-4096,-4096,-4096,-4096,-4096}});
    static_assert(frequency(note<Pitch::A,4>())==440 && table.increment[c]==357);
    const Instrument patch{&table,1,0};

    Job<Synth<1>> solo;
    MidiWindow keys{};
    Pcm mono{};
    CHECK(solo.pb(0,{&keys,&mono})==Result::stopped);
    CHECK(solo.prepare({nullptr,1,0})==Result::invalid);
    CHECK(solo.prepare(patch)==ok && solo.prepare(patch)==Result::invalid);
    CHECK(keys.append(1,{0x90,c,127},2)==sent);
    CHECK(keys.append(1,{0x90,c,63},6)==sent); // steals the first C
    CHECK(keys.append(1,{0x80,c,0},7)==sent);  // belongs to the stolen C
    CHECK(keys.append(1,{0xb0,64,127},10)==sent);
    CHECK(keys.append(1,{0x90,c,0},11)==sent);
    CHECK(keys.append(1,{0xb0,64,0},16)==sent);
    CHECK(solo.pb(0,{&keys,nullptr})==Result::invalid);
    CHECK(solo.pb(0,{&keys,&mono})==ok);
    CHECK(!mono.sample[1] && mono.sample[2]==4096 && mono.sample[6]==2048);
    CHECK(mono.sample[15]==2048 && mono.sample[17]==1024 && !mono.sample[18]);
    std::printf("solo %d stolen %d pedal %d tail %d end %d\n",mono.sample[2],
        mono.sample[6],mono.sample[15],mono.sample[17],mono.sample[18]);
    solo.stop();
    CHECK(solo.pb(1,{&keys,&mono})==Result::stopped);

    // One transformation, then a group of three sharing the same table as solo.
    Job<LimitVelocity> limit;
    CHECK(limit.prepare({})==ok);
    keys.clear();
    CHECK(keys.append(1,{0x90,c,120})==sent);
    CHECK(keys.append(1,{0x90,e,120})==sent);
    CHECK(keys.append(1,{0x90,g,120})==sent);
    MidiWindow chord{};
    CHECK(limit.pb(0,{&keys,&keys,63})==Result::invalid);
    CHECK(limit.pb(0,{&keys,&chord,63})==ok && chord.size()==3);
    CHECK(chord[1].message.b==63 && keys[1].message.b==120);

    alignas(64) Pcm cells[4];
    Track<Pcm,4,1> track;
    CHECK(track.prepare(cells));
    auto* out=track.edit(1);
    CHECK(out);
    Trio trio;
    Prepare* init=trio_prepare;
    Process* process=trio_pb;
    Service* service=trio_rr;
    Stop* stop=trio_stop;
    CHECK(init(&trio,&patch)==0 && process(&trio,0,nullptr)==2);
    const MidiAudio ports{&chord,out};
    CHECK(process(&trio,0,&ports)==0 && service(&trio)==1);
    CHECK(track.advance(1));
    auto piano=track.read();
    CHECK(piano && piano->sample[0]==6144);
    std::printf("trio %d velocity %u\n",piano->sample[0],unsigned(chord[0].message.b));

    // Compare three independently wired mono jobs against the same chord.
    Job<Synth<1>> individual[3];
    Pcm stems[3]{}, pair{}, separate{};
    for (Byte i=0;i<3;++i) {
        MidiWindow noteInput{};
        CHECK(noteInput.append(1,chord[i].message)==sent);
        CHECK(individual[i].prepare(patch)==ok);
        CHECK(individual[i].pb(0,{&noteInput,&stems[i]})==ok);
    }
    Job<Mixer> combine, master;
    CHECK(combine.prepare({})==ok);
    CHECK(combine.pb(0,{&stems[0],&stems[1],&pair})==ok);
    CHECK(master.prepare({})==ok && master.pb(0,{&pair,&stems[2],&separate})==ok);
    for (Count i=0;i<32;++i) CHECK(separate.sample[i]==piano->sample[i]);
    std::printf("matched 32 frames; mono %zu trio %zu table %zu bytes\n",
                sizeof(solo),sizeof(trio),sizeof(table));

    // First release creates a tail. Reuse it before stealing either held key.
    MidiWindow change{};
    CHECK(change.append(1,{0x80,e,0})==sent);
    CHECK(change.append(1,{0x90,71,127})==sent);
    CHECK(change.append(1,{0x80,e,0},1)==sent);
    Pcm other{};
    CHECK(trio.pb(1,{&change,&other})==ok && other.sample[0]==8192);
    CHECK(other.sample[31]==4096); // C and G continue out of phase
    stop(&trio);
    const MidiAudio stoppedPorts{&change,&other};
    CHECK(process(&trio,2,&stoppedPorts)==3);

    // Independent synth and one-shots. The two profiles share the same kernel.
    Sample low[64], high[64], sustained[64];
    for (Count i=0;i<64;++i) {
        low[i]=Sample(1000+i);
        high[i]=2000;
        sustained[i]=100;
    }
    Clip clips[47]{};
    clips[36]={low,64,0};
    clips[38]={high,64,0};
    clips[40]={sustained,64,0};
    clips[42]={high,64,1};
    clips[46]={low,64,1};
    for (Byte port=2;port<=3;++port) {
        Job<Sampler<4>> kit;
        CHECK(kit.prepare({clips,47,port})==ok);
        MidiWindow hits{};
        CHECK(hits.append(port,{0x90,36,100})==sent);
        CHECK(hits.append(port,{0x91,40,100})==sent);
        CHECK(hits.append(port,{0x90,36,100},6)==sent);
        CHECK(hits.append(port,{0x90,38,100},12)==sent);
        CHECK(hits.append(port,{0x80,36,0},13)==sent);
        CHECK(hits.append(port,{0xb0,7,63},14)==sent); // lane A half gain
        CHECK(hits.append(port,{0x90,37,100},16)==sent); // missing flip
        CHECK(hits.append(port,{0x92,46,100},20)==sent);
        CHECK(hits.append(port,{0x93,42,100},24)==sent); // closed hat chokes open
        Pcm drums{},bus{};
        CHECK(kit.pb(1,{&hits,&drums})==ok);
        CHECK(drums.sample[5]==1105 && drums.sample[6]==1100);
        CHECK(drums.sample[13]==2100 && drums.sample[14]==1100);
        CHECK(drums.sample[16]==100 && drums.sample[23]==1103 && drums.sample[24]==2100);
        Job<Mixer> sum;
        Job<Level> insert;
        CHECK(sum.prepare({})==ok && insert.prepare({})==ok);
        const auto* heldChord=track.read();
        CHECK(heldChord && sum.pb(1,{heldChord,&drums,&bus})==ok && bus.sample[0]==7244);
        CHECK(insert.pb(1,{&bus,&bus,16384})==ok && bus.sample[0]==3622);
        CHECK(heldChord->sample[0]==6144 && heldChord->sample[24]==6144);
        std::printf("%s retrigger %d flip %d CC %d missing %d choke %d bus %d\n",
            port==2?"Tracks":"Rhythm",drums.sample[6],drums.sample[13],
            drums.sample[14],drums.sample[16],drums.sample[24],bus.sample[0]);
    }

    // All D02 places, including the last release, pass through unchanged in time.
    keys.clear();
    for (Byte i=0;i<50;++i) CHECK(keys.append(1,{0xb0,1,i})==sent);
    CHECK(keys.append(1,{0x90,c,0},31)==sent);
    CHECK(limit.pb(1,{&keys,&chord,63})==ok && chord.size()==51);
    CHECK(chord[50].message.release() && chord[50].offset==31);

    // Invalid must precede mutation. The old MIDI contents remain until the
    // owner clears the failed destination, even though no events were added.
    const auto rejected=limit.pb(2,{&keys,&chord,0});
    CHECK(rejected==Result::invalid && chord.size()==51 && keys.size()==51);
    if (rejected!=ok) discard(chord);
    CHECK(chord.size()==0);
    MidiWindow silence{};
    CHECK(limit.pb(3,{&silence,&chord,63})==ok && chord.size()==0);

    // Exhaust the FIFO ledger, then fault after 31 samples of direct output.
    CHECK(solo.prepare(patch)==ok);
    MidiWindow repeated{};
    for (Byte i=0;i<51;++i) CHECK(repeated.append(1,{0x90,c,100})==sent);
    for (Count i=0;i<1285;++i) CHECK(solo.pb(i,{&repeated,&mono})==ok);
    alignas(64) Pcm delayed[4];
    Track<Pcm,4,1> send;
    CHECK(send.prepare(delayed,1285));
    auto* future=send.edit(1);
    CHECK(future);
    future->sample[31]=-1; // prior contents
    MidiWindow late{};
    CHECK(late.append(1,{0x90,c,100},31)==sent);
    const auto failed=solo.pb(1285,{&late,future});
    CHECK(failed==Result::fault && solo.rr()==Result::stopped);
    // Inspect only as the exclusive owner, before another tap can run.
    const int partial=future->sample[30];
    CHECK(partial==3232 && future->sample[31]==-1);
    if (failed!=ok) discard(*future);
    CHECK(send.advance(1286));
    const auto* current=send.read();
    CHECK(current);
    for (Sample x:current->sample) CHECK(x==0);
    CHECK(send.advance(1287));
    const auto* history=send.read(-1);
    CHECK(history);
    for (Sample x:history->sample) CHECK(x==0);
    std::printf("fault frame 30 %d delayed %d MIDI %u\n",
                partial,history->sample[30],chord.size());
    CHECK(solo.pb(1286,{&repeated,&mono})==Result::stopped);
    solo.stop();
    CHECK(solo.prepare(patch)==ok && solo.pb(1287,{&silence,&mono})==ok);
    CHECK(!mono.sample[0] && !mono.sample[31]);

    // One bounded RR attempt. Full serial output leaves the light pending.
    ByteStream tx;
    Job<ClockLamp> lamp;
    static_assert(decltype(lamp)::work.hasRR && !Trio::work.hasRR);
    CHECK(lamp.prepare({&tx})==ok && lamp.rr()==Result::idle);
    Byte buf[64]{};
    CHECK(tx.write(buf,64));
    MidiWindow sync{};
    CHECK(sync.append(1,{0xf8,0,0},31)==sent);
    CHECK(lamp.pb(0,{&sync})==ok && lamp.rr()==Result::idle);
    CHECK(tx.read(buf,64) && lamp.rr()==ok && tx.read(buf,1) && buf[0]==1);
    CHECK(lamp.rr()==Result::idle);
    CHECK(Fixed16::scale(-1,16384)==0 && Floating<float>::scale(-1,16384)==-1);
    std::printf("lamp %u fixed half %d float half %d\n",unsigned(buf[0]),
        Fixed16::scale(-1,16384),Floating<float>::scale(-1,16384));
}
