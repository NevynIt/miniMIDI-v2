// Feed the same cable, Patchbay, 64-frame rack and stereo mixer as the board.
// No audio backend. The parent compares the result through a private pipe.
#include "score.hpp"
#include "live.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <unistd.h>

namespace {
std::vector<engine::Midi> notes;
}
namespace duet {
UsbWindow::UsbWindow() : owner(false) {}
UsbWindow::~UsbWindow() = default;
void send(int p, int s, int a, int b) {
    band::input({uint8_t(p), uint8_t(s >> 4), uint8_t(s), uint8_t(a), uint8_t(b)});
}
} // namespace duet
bool studio::scripted() {
    return false;
}
void band::release() {
    notes.clear();
}
void band::output(unsigned dest, engine::Midi m) {
    assert(dest == 0 && m.port == 1);
    notes.push_back(m);
}
int main() {
    if (isatty(STDOUT_FILENO) || !engine::init())
        return 1;
    engine::reset();
    engine::Frame in[64]{}, out[64]{};
    unsigned i = 0;
    for (unsigned frame = 0; frame < phrase::length * 48; frame += 64) {
        if (i < 8 && frame == 48 * phrase::due(i)) {
            auto m = phrase::event(i++);
            band::input({1, m.cin, m.status, m.key, m.value});
            assert(notes.size() == 1);
        }
        if (!engine::process(in, out, notes) || fwrite(out, sizeof out, 1, stdout) != 1)
            return 2;
        notes.clear();
    }
    return i == 8 ? 0 : 3;
}
