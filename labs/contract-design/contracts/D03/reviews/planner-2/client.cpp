#include "D03/v2/contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::processing;
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

using Duo = Job<Synth<2>>;
MINIMIDI_JOB_V1(duo, Duo)
int main() {
    static_assert(!Duo::work.hasRR && Job<ClockLamp>::work.hasRR);
    static_assert(Duo::work.maxEvents()==51);
    constexpr Tables probe{Pcm{{1200}}, {}}; // stationary wave for an exact amplitude check
    Instrument patch{&probe,5,2};
    Duo voices;
    auto bad = voices.prepare({nullptr,5,2});
    CHECK(bad==Result::invalid && duo_prepare(&voices,&patch)==0);
    Job<LimitVelocity> limit;
    CHECK(limit.prepare({})==Result::ok);
    MidiWindow input{}, output{};
    for (unsigned i=0;i<51;++i)
        CHECK(input.append(5,{0x92,64,127})==Delivery::ok);
    CHECK(limit.pb(0,{&input,&output,63})==Result::ok);
    CHECK(output.size()==51 && output[50].message.b==63);
    Pcm scratch{};
    for (Block block=0;block<1285;++block)
        CHECK(voices.pb(block,{&output,&scratch})==Result::ok);
    CHECK(scratch.sample[31]==1200);
    CHECK(limit.pb(1,{&input,&output,0})==Result::invalid);
    unsigned retained=output.size();
    CHECK(retained==51 && output[50].message.b==63);
    discard(output);
    CHECK(!output.size() && input.size()==51);

    Track<Pcm,8,2> ring;
    alignas(64) Pcm cells[8];
    CHECK(ring.prepare(cells,1285));
    MidiWindow late{};
    CHECK(late.append(5,{0x92,64,127},19)==Delivery::ok);
    auto dest=ring.edit(2);
    CHECK(dest);
    MidiAudio ports{&late,dest};
    CHECK(duo_pb(&voices,1285,&ports)==std::uint32_t(Result::fault));
    CHECK(voices.rr()==Result::stopped);
    discard(*dest);
    duo_stop(&voices);
    CHECK(ring.advance(1288));
    const auto* history=ring.read(-1);
    CHECK(history);
    for (auto sample:history->sample) CHECK(sample==0);
    CHECK(voices.prepare(patch)==Result::ok);
    MidiWindow empty{};
    CHECK(voices.pb(1288,{&empty,&scratch})==Result::ok && !scratch.sample[0]);
    std::printf("badSetup=%d retained=%u discarded=%u source=%u delayed=%d reset=%d\n",
                bad==Result::invalid,retained,output.size(),input.size(),
                history->sample[18],scratch.sample[0]);
    voices.stop();
    limit.stop();
}
