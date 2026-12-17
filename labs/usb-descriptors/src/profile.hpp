#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace mm {
using Bytes = std::vector<uint8_t>;
struct Profile {
    int channels = 4;
    std::string product = "miniMIDI USB Lab";
    std::vector<std::string> names{"mM_MIDI 1", "mM_MIDI 2", "mM_LEDS", "mM_SYNTH"};
};
struct Image {
    Bytes device, config;
    std::vector<std::string> strings;
    int audio_len = 0;
};
struct Endpoint {
    unsigned interface, address, attributes, bytes, interval;
};
std::vector<Endpoint> endpoints(const Bytes&);
struct Limits {
    int bytes = 0, peak = 0, periodic_ns = 0, dpram = 0;
};
constexpr int capture = 1, playback = 2, clock_id = 1, msc_out = 6;
Limits budget(int channels);
Image generate(const Profile& profile);
std::vector<std::string> inspect(const Profile&, const Image&);
std::string describe(const Profile&);
std::string header(const Profile&);
} // namespace mm
