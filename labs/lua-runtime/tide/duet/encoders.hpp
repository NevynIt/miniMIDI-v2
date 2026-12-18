#pragma once
#include <algorithm>
namespace duet {
// APC Key 25 mk2 panel CC 48..55. GridPico's fixture sends 1 and 127.
constexpr int turn(int knob, int current, int value) {
    const int delta = value == 64 ? 0 : value < 64 ? value : value - 128;
    const bool discrete = knob == 0 || knob == 3 || knob == 4;
    return std::clamp(current + (discrete ? delta : delta * 2), 0, discrete ? 3 : 127);
}
constexpr unsigned synthSend = 1u << 16;
} // namespace duet
