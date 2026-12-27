#include "contract.hpp"
using namespace minimidi::d02;

// Producers own these slots exclusively until publication.
constexpr Window chord{10, {
    {0x90,48,90,0}, {0x90,52,90,0}, {0x90,55,90,0}, {0x90,59,90,0},
    {0x90,62,90,0}, {0x90,65,90,0}, {0x90,69,90,0}, {0x90,72,90,0},
    {0x90,76,90,0}, {0x90,79,90,0}
}};
static_assert(chord.count == 10 && chord.event[9].a == 79);

// Local score fixture: 16 simultaneous releases then 16 new attacks.
constexpr Window score = [] {
    Window w{};
    for (std::uint8_t key=48; key<64; ++key)
        w.event[w.count++] = {0x80,key,32,0};
    for (std::uint8_t key=48; key<64; ++key)
        w.event[w.count++] = {0x90,key,96,0};
    return w;
}();
static_assert(score.count == 32 && score.event[15].status == 0x80);
static_assert(score.event[16].a == 48 && score.event[16].status == 0x90);

// Two raw cables, simultaneous at offset 5, followed by clock at 31.
// Prepared order A then B. One merged local destination, no sender tag.
constexpr Window a{2, {{0x92,60,0,0}, {0xf8,0,0,0}}};
constexpr Window b{1, {{0x94,60,99,1}}};
constexpr std::uint8_t ta[]{5,31}, tb[]{5};
constexpr Window merged{3, {{0x90,60,0,0},{0x90,60,99,0},{0xf8,0,0,0}}};
constexpr std::uint8_t offsets[]{ta[0],tb[0],ta[1]};
static_assert(merged.event[0].b == a.event[0].b && merged.event[1].b == b.event[0].b);
static_assert(offsets[0] == offsets[1] && offsets[2] == 31);

// Compatible consumers borrow the same prefix. Illustrative declarations.
void record(const Window&, const std::uint8_t*);
void instrument(const Window&, const std::uint8_t*);
void fanout() {
    record(merged, offsets);
    instrument(merged, offsets);
}

constexpr unsigned capacity = sizeof(score.event)/sizeof(Event);
static_assert(capacity == 47 && capacity-score.count == 15);
static_assert(16 > capacity-score.count); // reject intact 16-event group
static_assert(47 + 1 > capacity); // full: retain release upstream
static_assert((129+capacity-1)/capacity == 3); // dedicated detach drain

// Independent byte directions. RX wraps after 'I'. TX accepts only 'O'.
struct Bytes { std::uint8_t data[64]; }; // dummy storage only
constexpr Bytes rx = [] { Bytes x{}; x.data[63]='I'; x.data[0]=10; return x; }();
constexpr std::uint8_t tx[] = {'O','K',10};
static_assert((64u&63u)==0 && rx.data[0]==10 && rx.data[63]=='I');
static_assert(tx[1]=='K' && sizeof(tx)-1==2);
constexpr unsigned old_generation=7, rebound=8;
static_assert(old_generation != rebound); // reject old reply after detach

// Full valid prefix, then a separate release which must not overwrite it.
constexpr Window full = [] {
    Window w = score;
    for (unsigned i=32; i<capacity; ++i)
        w.event[w.count++] = {0xb0,1,64,0};
    return w;
}();
constexpr Event due{0x80,48,0,0};
static_assert(full.count == capacity && full.event[46].status == 0xb0);
static_assert(due.status == 0x80 && capacity-full.count == 0);
constexpr Window system_messages{3, {{0xf2,1,2,0},{0xf3,7,0,0},{0xf6,0,0,0}}};
static_assert(system_messages.event[1].b == 0);

// Producer admission vectors. A coupled transform needs one free place
// on each output. No input retirement or release-map update on refusal.
constexpr unsigned free_left = capacity - score.count, free_right = 0;
static_assert(!(free_left >= 1 && free_right >= 1));
static_assert(free_left < 16 && capacity >= 16); // intact only on empty service here

// Earlier deposit at 31, later arrival at 5. Separate sorted sources
// yield note then clock. On a tie A precedes B even if B arrived first.
constexpr std::uint8_t deposited = 31, incoming = 5;
constexpr std::uint8_t ordered[]{incoming, deposited};
static_assert(ordered[0] == 5 && ordered[1] == 31);
static_assert(ta[0] == tb[0] && merged.event[0].b == 0 && merged.event[1].b == 99);

// A slipped release at 31 and a new attack at 0 cannot share a window.
// Expected schedule: delayed release alone in t+1, attack in t+2.
constexpr unsigned release_frame = 32 + 31, attack_frame = 64;
static_assert(32 < release_frame && release_frame < attack_frame);

// Detach trace: suppress queued attack, await already granted one,
// then release it. Independent source B keeps its C4.
constexpr unsigned queued_cancelled = 1, granted = 1, unrelated = 1;
static_assert(granted + unrelated - 1 == unrelated && queued_cancelled == 1);
static_assert((129+3)/4 == 33);

// TX at consumed=62, produced=66. Grant two bytes before wrap.
// Short completion accepts one. Stop with three bytes still pending.
constexpr unsigned consumed_after = 62+1;
static_assert((consumed_after & 63) == 63 && 66-consumed_after == 3);
