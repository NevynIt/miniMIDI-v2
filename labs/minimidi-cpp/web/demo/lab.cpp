#include <minimidi/windows.hpp>
#include <new>

using namespace minimidi;
using Small = Track<Pcm, 8, 2>;
using Music = Track<Pcm, 1024, 2>;
static Small track;
alignas(64) static Pcm storage[Small::slots];

extern "C" {
bool restart() {
    track.~Small();
    new (&track) Small{};
    return track.prepare(storage);
}

bool step() {
    return track.advance(track.current() + 1);
}

int stamp(int offset, int value) {
    auto cell = track.edit(offset);
    if (!cell) return 0;
    cell->sample[0] = value;
    return 1;
}

int sample(int offset) {
    auto cell = track.read(offset);
    return cell ? cell->sample[0] : 65536;
}

double position() { return track.current(); }
int small_bytes() { return sizeof(Small); }
int music_bytes() { return sizeof(Music); }
}
