#pragma once
#include <cstdint>

// R02 Switchback's first four attacks in a shorter, block-aligned rhythm.
// SOF index k here is relative to the first recorded IN packet.
namespace phrase {
constexpr unsigned length = 896;
constexpr unsigned first = 64, stride = 192, gate = 96;
constexpr uint8_t keys[] = {62, 69, 72, 74}, velocity[] = {107, 85, 93, 113};
struct Packet {
    uint8_t cin, status, key, value;
};
constexpr Packet event(unsigned i) {
    return i % 2 ? Packet{8, 0x80, keys[i / 2], 0} : Packet{9, 0x90, keys[i / 2], velocity[i / 2]};
}
constexpr unsigned due(unsigned i) {
    return first + stride * (i / 2) + (i % 2 ? gate : 0);
}
static_assert(sizeof(Packet) == 4 && due(7) < length);
} // namespace phrase
