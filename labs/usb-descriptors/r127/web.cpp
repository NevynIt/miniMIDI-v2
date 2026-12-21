// The same Desk, FIFOs, R120 matrices and wire checks as the reference test.
#include "model.hpp"
#include <cstdio>
#include <cstdlib>
namespace {
using namespace r127;
Model model;
bool correct;
constexpr unsigned auditionMs = 2000;
int16_t audio[auditionMs * Frames * 2];
struct Music {
    BridgePort tx{}, rx{};
    Wire pipeline[Hop]{};
    void start(Matrix route, Role sender) {
        new (this) Music{};
        tx.start(sender, 1, Matrix::Straight);
        rx.start(other(sender), 1, route);
        tx.out.enable(true);
        rx.in.enable(true);
        for (unsigned j = 0; j < Hop; ++j)
            tx.encode(j, pipeline[j], {});
    }
} music;
} // namespace

extern "C" const char* r127Run(int matrix, int ppm, int feedback) {
    if (matrix >= 0) {
        if (matrix > 4 || ppm < -300 || ppm > 300)
            return "{}";
        model.begin(Matrix(matrix), ppm);
        correct = feedback;
    }
    model.advance(1000, correct);
    static char text[640];
    auto& a = model.a;
    auto& c = model.c;
    auto lane = [](const Desk& s, char* b) {
        auto& o = s.p.out;
        auto& i = s.p.in;
        snprintf(b, 224, "{\"out\":[%u,%u],\"in\":[%u,%u],\"frames\":%u,\"changes\":%u,\"fault\":%u}", o.low,
                 o.high, i.low, i.high, s.matched,
                 i.shortPackets + i.longPackets + o.shortPackets + o.longPackets, s.first);
    };
    char one[224], two[224];
    lane(a, one);
    lane(c, two);
    snprintf(text, sizeof text, "{\"ms\":%u,\"errors\":%u,\"a\":%s,\"c\":%s}", model.elapsed,
             a.errors + c.errors, one, two);
    return text;
}

// The audition is separate from the dense, non-musical stress vector.
// Send an alternating line and its answer through the same PCM path.
extern "C" const int16_t* r127Play(int matrix, int c) {
    if (matrix < 0 || matrix > 4)
        return nullptr;
    music.start(Matrix(matrix), c ? Role::C : Role::A);
    constexpr unsigned pitch[] = {401, 477, 601, 714, 601, 477, 401, 357};
    for (unsigned k = 0; k < auditionMs; ++k) {
        Stereo input{}, output{}, wire{};
        const unsigned beat = k / 250, ch = beat % 2;
        const auto step = pitch[(beat + (c ? 2 : 0)) % 8];
        for (unsigned j = 0; j < Frames; ++j) {
            int t = (k % 250) * Frames + j;
            int tri = std::abs(int((t * step) & 65535) - 32768) - 16384;
            // Small attack and a linear release.
            input.pcm[2 * j + ch] = int16_t(tri * std::min(t * 50, 12000 - t) / 32768);
        }
        auto& m = music;
        m.tx.out.receive(input.pcm, Frames);
        m.tx.out.playback(wire);
        auto& w = m.pipeline[k % Hop];
        if (!m.rx.decode(k, &w, output))
            return nullptr;
        m.rx.in.record(output);
        if (m.rx.in.transmit(audio + k * 96) != Frames)
            return nullptr;
        m.tx.encode(k + Hop, w, wire);
    }
    return audio;
}
