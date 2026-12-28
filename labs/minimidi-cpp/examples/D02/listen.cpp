#include <minimidi/midi.hpp>

// Listening fixture only. Two ports, 16 sixteenths at 125 BPM, 48 kHz mono.
namespace {
using namespace minimidi;
constexpr unsigned stepFrames = 5760, frames = 16 * stepFrames;
std::int16_t audio[2][frames];
constexpr Byte keys[] = {36,43,48,52,55,60,62,64,67,72,76,79};
// Rounded 16-bit phase increments for these keys, A4 = 440 Hz.
constexpr std::uint16_t increment[] = {89,134,179,225,268,357,401,450,535,715,900,1070};
constexpr Byte lead[] = {0,76,79,0,72,0,67,72,0,76,0,79,76,72,67,0};
constexpr Byte chords[4][10] = {
    {36,43,48,52,55,60,62,64,67,72}, {43,55,62,67}, {48,55,60,64}, {43,52,55,62}
};

struct Voice {
    std::uint16_t phase;
    Byte velocity;
    std::int16_t next(std::uint16_t delta, Byte envelope) {
        if (!velocity) return 0;
        phase += delta;
        const std::int16_t triangle = 64 - (phase < 32768 ? phase >> 8 : (65535-phase) >> 8);
        const Byte level = (velocity * envelope) >> 7;
        return triangle * level;
    }
};
}
extern "C" std::int16_t* render(int gate, int melody) {
    if (gate < 1 || gate > 4) return nullptr;
    Voice voices[2][12]{};
    for (Byte step=0; step<16; ++step) {
        MidiWindow left{}, right{}, merged{};
        const Byte beat = step / 4;
        // First block of each step. Release prior keys before equal-time attacks.
        if (step >= gate && step%4 == gate%4)
            for (Byte k : chords[(step-gate)/4])
                if (k && left.append(1,{0x80,k,0}) != Delivery::ok) return nullptr;
        if (step%4 == 0)
            for (Byte k : chords[beat])
                if (k && left.append(1,{0x90,k,Byte(beat ? 54 : 32)}) != Delivery::ok) return nullptr;
        if (melody && step && lead[step-1] &&
            right.append(2,{0x91,lead[step-1],0}) != Delivery::ok) return nullptr;
        if (melody && lead[step] &&
            right.append(2,{0x91,lead[step],105}) != Delivery::ok) return nullptr;
        if (merged.merge(left,right) != Delivery::ok) return nullptr;
        for (Byte j=0; j<merged.size(); ++j) {
            const auto& e = merged[j];
            for (Byte i=0; i<12; ++i)
                if (keys[i]==e.message.a)
                    voices[e.port-1][i] = {0,Byte(e.message.release()?0:e.message.b)};
        }
        // Remaining blocks have no events. Taper both ends of each hit.
        for (Byte lane=0; lane<2; ++lane) {
            auto* out = audio[lane]+step*stepFrames;
            const auto age = lane ? 0u : step%4;
            for (std::uint16_t n=0; n<stepFrames; ++n) {
                Byte env=127;
                if (!age && n<256) env=n/2;
                if ((lane || int(age+1)==gate) && n>=stepFrames-512)
                    env=(stepFrames-1-n)/4;
                std::int16_t sum=0;
                for (Byte i=0; i<12; ++i)
                    sum += voices[lane][i].next(increment[i],env);
                out[n]=sum;
            }
        }
    }
    return audio[0];
}
