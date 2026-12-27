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

// Separate run. HAL borrows this exact range after producer publication.
// Declaration only. Successful submission assumed in this illustration.
void submit_tx(const Mono& samples);
void at_six(Mono (&lane)[8]) {
    lane[slot(6,3,mask)][0] = 12000;
    submit_tx(lane[slot(6,3,mask)]); // freeze slot 1 until completion
    lane[slot(6,2,mask)][31] = 40; // independent range
}
// Same epoch, binding and lane, timely phase, one pending delivery.
constexpr std::uint64_t expected = 17;
constexpr std::uint64_t arrived = 9;
static_assert(arrived != expected); // drop before looking up destination
