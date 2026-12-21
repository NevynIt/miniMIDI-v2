// Keep the entire inner loop and its waveform table in SRAM. The
// standalone and switchable firmware link this same translation unit.
#include "solo.hpp"
namespace r88 {
void Player::render(int16_t* mono) {
    int mix[48];
    keys.render(mix, {});
    auto gain = dsp::midiLevel(state.level);
    for (unsigned i = 0; i < 48; i++)
        mono[i] = dsp::scale(dsp::saturate(mix[i]), gain);
    state.frames += 48;
    state.voices = keys.active();
}
} // namespace r88
