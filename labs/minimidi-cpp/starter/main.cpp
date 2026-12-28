#include <minimidi/windows.hpp>
#include <iostream>

int main() {
    minimidi::Pcm storage[8]{};
    minimidi::Track<minimidi::Pcm, 8, 2> track;
    if (!track.prepare(storage)) return 1;

    auto* block = track.edit();
    if (!block) return 1;
    block->add(0, 24000);
    block->add(0, 12000);

    if (!track.advance(1)) return 1;
    const auto* previous = track.read(-1);
    if (!previous) return 1;
    std::cout << "Previous block, first sample = " << previous->sample[0] << '\n';
    return previous->sample[0] == 32767 ? 0 : 1;
}
