// Build this lesson without -DNDEBUG.
// Disabling assertions removes setup calls inside assert.
// Later writes could then use a null pointer.
// In an application call prepare separately and stop on failure.
#include <minimidi/windows.hpp>
#include <cassert>
#include <type_traits>

int main() {
    // Setup
    using Ring = minimidi::Track<minimidi::Pcm, 8, 2>;
    static_assert(Ring::slots == 8 && Ring::future == 2 && Ring::history == 5);
    static_assert(!std::is_copy_constructible_v<Ring>);
    static_assert(!std::is_copy_assignable_v<Ring>);
    minimidi::Pcm storage[8]{};
    Ring track;
    assert(!track.read());
    assert(track.prepare(storage));
    assert(!track.prepare(storage));
    assert(!track.read(-6) && !track.edit(3));

    // Mix
    {
        auto* block = track.edit();
        assert(block);
        block->add(0, 24000);
        block->add(0, 12000);
        assert(block->sample[0] == 32767);
        auto* next = track.edit(1);
        assert(next);
        next->add(0, 8000);
    }

    // Advance
    minimidi::Block target = track.current() + 1;
    assert(track.advance(target));
    assert(track.read(-1) && track.read(-1)->sample[0] == 32767);
    assert(track.read() && track.read()->sample[0] == 8000);
    assert(!track.advance(0));
    assert(!track.advance(minimidi::last_block));

    // Borrow
    Ring::Transfer<const minimidi::Pcm> output = track.borrow(-1);
    assert(output.data && output.data->sample[0] == 32767);
    Ring::Ticket echo = output.ticket;
    assert(echo.owner == &track && echo.id != 0);
    assert(track.read(-1) && !track.edit(-1));
    assert(!track.receive(1).data);
    assert(!track.advance(6));
    assert(track.complete(echo, true));
    assert(!track.complete(echo, true));

    // Replace
    auto input = track.receive(1);
    assert(input.data && !track.read(1));
    *input.data = minimidi::Pcm{};
    input.data->add(0, 4000);
    assert(track.complete(input.ticket, true));
    assert(track.read(1) && track.read(1)->sample[0] == 4000);
    auto retry = track.receive(1);
    assert(retry.data);
    assert(track.complete(retry.ticket, false));
    assert(track.read(1) && track.read(1)->sample[0] == 0);
    assert(track.advance(6));
}
