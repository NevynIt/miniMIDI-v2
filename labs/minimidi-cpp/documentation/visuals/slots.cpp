// Verify the two columns of the Architecture comparison against real storage.
#include <minimidi/windows.hpp>
#include <array>
#include <cassert>
#include <iostream>

int main() {
    using Ring = minimidi::Track<minimidi::Pcm, 8, 2>;
    minimidi::Pcm storage[8]{};
    Ring track;
    assert(track.prepare(storage, 5));
    for (int offset = -5; offset <= 2; ++offset) {
        auto* block = track.edit(offset);
        assert(block);
        block->sample[0] = 100 + offset + 5;
    }

    // Keep only indices and sample values across advance, never a local view.
    auto snapshot = [&] {
        std::array<int, 8> blocks{};
        for (int offset = -5; offset <= 2; ++offset) {
            const auto* block = track.read(offset);
            assert(block);
            const auto slot = block - storage;
            const int number = static_cast<int>(track.current()) + offset;
            assert(slot == number % 8);
            assert(block->sample[0] == (number == 8 ? 0 : 100 + number));
            blocks[slot] = number;
        }
        return blocks;
    };
    const auto before = snapshot();
    const auto loan = track.borrow(-5);
    assert(loan.data && loan.data->sample[0] == 100);
    assert(!track.advance(6));
    assert(track.current() == 5 && snapshot() == before);
    // The simulated reader has stopped. The owner can accept its ticket.
    assert(track.complete(loan.ticket, true));
    assert(track.advance(6) && track.current() == 6);
    const auto after = snapshot();
    for (unsigned slot = 0; slot < before.size(); ++slot)
        std::cout << slot << ' ' << before[slot] << ' ' << after[slot] << '\n';
}
