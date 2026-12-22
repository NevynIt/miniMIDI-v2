#pragma once
namespace score {
struct Result {
    unsigned n, crc, bar[8], energy, peak, worst, compute, over, asked, got, fault, keys, ons, offs, turn,
        drops, gates, voices;
};
extern Result result;
void init();
bool play();
void service();
void panic();
bool idle();
} // namespace score
