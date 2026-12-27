#include "contract.hpp"
#include "../../D01/final/contract.hpp"
#include "../../D02/final/contract.hpp"
#include <cstddef>
using namespace minimidi;
using U = std::uint32_t;
using I = std::int16_t;
using Lane = I[32];
using Window = d02::Window;
using Byte = std::uint8_t;
using Wave = I[256];

// Example package layouts only. One invocation handles the entire block.
// This private action encoding illustrates gate changes, not a MIDI port.
struct Action { Byte frame, gate, key, velocity; };
struct State { U phase, step; I level, filter; };
struct Voice {
    State state;
    const Wave* table;
    const Action* actions;
    U count;
    Lane* out;
};
static_assert(sizeof(State)==12 && sizeof(Action)==4 && sizeof(Lane)==64);
static_assert(sizeof(Wave)==512 && offsetof(Voice,state)==0);
#if UINTPTR_MAX == UINT32_MAX
static_assert(sizeof(Voice)==28 && alignof(Voice)==4);
static_assert(offsetof(Voice,table)==12 && offsetof(Voice,actions)==16);
static_assert(offsetof(Voice,count)==20 && offsetof(Voice,out)==24);
#endif
extern "C" {
    d03::Entry voice_init, voice_pb, voice_stop;
    d03::Entry manager_pb, transform_pb, mix_pb, sample_pb, delay_pb;
    d03::Entry clock_pb, mixed_pb, meter_rr;
}

// Separate stopped and live phases. The owner checks each result.
U prepare(Voice& v) { return voice_init(&v); }
U standalone(Voice& v) { return voice_pb(&v); }
U after_drain(Voice& v) { return voice_stop(&v); }

// Three explicit jobs share the same symbol and immutable table.
// The manager alternative owns the array instead. Never schedule both.
struct Trio { Voice voice[3]; };
constexpr Wave wave{};
constexpr Action c[]{{0,1,60,96}};
constexpr Action e[]{{0,1,64,96}};
constexpr Action g[]{{0,1,67,96}};
extern Lane outputs[3];
constexpr Trio prepared{{{{},&wave,c,1,&outputs[0]},
                         {{},&wave,e,1,&outputs[1]},
                         {{},&wave,g,1,&outputs[2]}}};
static_assert(prepared.voice[0].table == prepared.voice[2].table);
static_assert(prepared.voice[0].out != prepared.voice[1].out);
struct Manager {
    Trio slots;
    const Window* notes;
    const Byte* offsets;
    U pending[128]; // single-route FIFO counts, including stolen notes
    U identity[3], age[3]; // example assignment bookkeeping
};
U batch(Manager& m) { return manager_pb(&m); }
using Job = d03::Entry*;
constexpr Job individual[]{voice_pb,voice_pb,voice_pb};
U second_job(Trio& t) { return individual[1](&t.voice[1]); }

// One-slot projection: attack A, steal for B at 8, late Off A at 12,
// Off B then retrigger C at 20. No action for the stolen A's Off.
constexpr Window notes{5,{{0x90,60,96,0},{0x90,62,90,0},{0x80,60,0,0},
                          {0x90,62,0,0},{0x90,62,80,0}}};
constexpr Byte when[]{0,8,12,20,20};
constexpr Action actions[]{{0,1,60,96},{8,0,60,0},{8,1,62,90},
                           {20,0,62,0},{20,1,62,80}};
static_assert(notes.count==5 && when[2]==12 && actions[3].frame==20);
static_assert(!actions[3].gate && actions[4].gate);

// All MIDI edges below are implicit-zero offsets for these untimed cases.
struct Transform { const Window* in; Window* out; Byte transpose; };
struct Mix { const Lane* left; const Lane* right; const I* gain_q15; Lane* out; };
struct Sampler { const Window* in; const Lane* ready; U cursor; Lane* out; };
struct Delay { const Lane* history; Lane* out; I feedback; };
struct Clock { const Window* system; U pulses; };
struct Mixed { const Window* in; Window* send; const Lane* dry; Lane* wet; I level; };
struct Meter { const Lane* frozen; U next, peak; };

// Independent call sites. Bind only the matching layout to each symbol.
U run(Transform& x) { return transform_pb(&x); }
U run(Mix& x) { return mix_pb(&x); }
U run(Sampler& x) { return sample_pb(&x); }
U run(Delay& x) { return delay_pb(&x); }
U run(Clock& x) { return clock_pb(&x); }
U run(Mixed& x) { return mixed_pb(&x); }
U turn(Meter& x) { return meter_rr(&x); }
static_assert(d01::slot(8,-1,7)==7);
#if UINTPTR_MAX == UINT32_MAX
static_assert(sizeof(Trio)==84 && sizeof(Manager)==628);
#endif
