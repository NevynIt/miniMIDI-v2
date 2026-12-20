#include "concert.hpp"
#include "fx.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
using namespace concert;
Node nodes[3];
Wire lanes[3][Ring];
void velvetTest() {
    constexpr uint8_t program[] = {
#include "velvet.inc"
    };
    auto decoded = dsp::load(program, sizeof program);
    studio::Fx original;
    assert(decoded && original.load(std::move(decoded.program)));
    Velvet a, b;
    a.prepare(false);
    b.prepare(true);
    for (unsigned j = 0; j < 128; ++j) {
        original.cc(74, j);
        if (j == 36) {
            original.cc(71, 5);
            original.cc(7, 86);
            b.carry(a);
        }
        int16_t input[64];
        for (unsigned i = 0; i < 64; i++)
            input[i] = int16_t(i * 12345 + j * 973);
        Block left, right;
        memcpy(left, input, sizeof left);
        memcpy(right, input + Frames, sizeof right);
        assert(original.process(input));
        auto& chosen = j < 36 ? a : b;
        chosen.block(left, j);
        chosen.block(right, j);
        assert(!memcmp(left, input, sizeof left) && !memcmp(right, input + Frames, sizeof right));
    }
}
int main(int argc, char** argv) {
    assert(argc == 5);
    velvetTest();
    unsigned n = atoi(argv[1]) * Second, e = atoi(argv[2]), u = atoi(argv[3]);
    FILE* out = fopen(argv[4], "wb");
    assert(out && ((!e && !u) || (e > Hop + 1 && u > e && u < n)));
    for (unsigned i = 0; i < 3; i++) {
        assert(nodes[i].prepare(Board(i), n));
        for (unsigned j = 0; j < Hop; j++)
            nodes[i].prime(j, lanes[i][j]);
    }
    for (unsigned k = 0; k < n; k++) {
        if (k == e - Hop - 1)
            nodes[B].request = 1;
        if (k == u - 1)
            nodes[C].request = 2;
        for (unsigned i = 0; i < 3; i++)
            nodes[i].process(k, lanes[(i + 1) % 3][k % Ring], lanes[(i + 2) % 3][k % Ring],
                             lanes[i][(k + Hop) % Ring]);
        assert(fwrite(&nodes[A].take, sizeof(Take), 1, out) == 1);
    }
    assert(!fclose(out));
    auto &a = nodes[A], &b = nodes[B], &c = nodes[C];
    printf("node=%zu cues=%u scenes=%u errors=%u queue=%u attacks=%u releases=%u held=%u peak=%u edit=%u "
           "undo=%u returns=%u\n",
           sizeof(Node), a.actions, a.player.scenes, a.player.errors, a.player.maxQueue, b.attacks,
           b.releases, b.held, b.peakHeld, c.edit, c.undo, a.returns);
    assert(!a.errors && !b.errors && !c.errors && !a.player.errors && !a.player.seq.stats().overflow &&
           a.player.write == a.player.read);
    assert(a.returns == n - 2 * Hop && a.actions == b.actions && a.actions == c.actions &&
           b.attacks == b.releases && !b.held && c.edit == e && c.undo == u);
}
