#include "contract.hpp"
using minimidi::d01::slot;

using Mono = std::int16_t[32];
static_assert(sizeof(Mono) == 64);
constexpr unsigned mask = 7; // N=8, F=3, H=4
static_assert(slot(6,-5,mask) == slot(6,3,mask));
static_assert(slot(6,4,mask) == slot(6,-4,mask));
static_assert(slot(7,1,mask) == 0);
static_assert(slot(1ULL<<32,-1,mask) == 7);
static_assert(slot(9,0,mask) == slot(17,0,mask)); // different deliveries

// Walk selected samples, with the owner's resets shown explicitly.
constexpr bool take() {
    Mono lane[8]{};
    const Mono* reader = lane;
    lane[slot(6,3,mask)][0] = 12000;
    lane[2][0] = 102; // oldest
    lane[slot(7,3,mask)][0] = 0;
    lane[slot(8,3,mask)][0] = 0;
    lane[slot(9,3,mask)][0] = 0;
    const auto packed = reader[slot(9,0,mask)][0]; // A advances
    lane[slot(10,3,mask)][0] = 0;
    auto* tap = lane[slot(10,-1,mask)];
    tap[0] = -6000; // replace history
    const auto delayed = reader[slot(10,-1,mask)][0]; // B lags
    tap[0] += 500; // explicit sum, known in range
    return packed == 12000 && delayed == -6000 && tap[0] == -5500
        && lane[2][0] == 0;
}
static_assert(take());

// Separate run. Illustrative external boundary, no HAL implementation.
void publish_to_core1(const Mono& samples);
void at_six(Mono (&lane)[8]) {
    lane[slot(6,3,mask)][0] = 12000;
    publish_to_core1(lane[slot(6,3,mask)]); // frozen even before submission
    lane[slot(6,2,mask)][31] = 40; // assuming independent coherence
}
static_assert(slot(6,3,mask) == slot(10,-1,mask)); // edit needs retirement
static_assert(slot(6,3,mask) == slot(14,3,mask)); // later recycle
static_assert(slot(6,3,mask) == slot(6,-5,mask)); // immediate conflict
// Same epoch, binding and lane. Timed delivery must still match exactly.
constexpr std::uint64_t expected = 17, arrived = 9;
static_assert(arrived != expected);

// Independent direct RX failure trace. No CPU access while reserved.
// Model one dirty sample AFTER confirmed retirement, still unpublished.
constexpr bool recovered_history() {
    Mono lane[8]{};
    lane[1][0] = 999; // rejected partial payload for block 9
    for (auto& sample : lane[1]) sample = 0; // owner recovery before exposure
    return lane[slot(10,-1,mask)][0] == 0;
}
static_assert(recovered_history());

// Admission vectors, not runtime checks. -129 samples lies in block -5.
static_assert(-5*32 + 31 == -129);
static_assert(8-1-3 < 5 && 16-1-3 >= 5);
static_assert(slot(0,-4,mask) == 4); // padding, no delivery
constexpr auto last = UINT64_MAX >> 5;
static_assert((1ULL<<59)-3 > last-3);
