#include "recovery.hpp"
#include <cassert>
#include <cstdio>
using namespace recovery;
static Node nodes[3];
static Wire lanes[3][Ring];
static Block clean[Slots], dry[Slots];
void run(Board lost, bool stale = false, FILE *capture = nullptr) {
  for (unsigned i = 0; i < 3; i++) {
    auto &n = nodes[i];
    n = Node{Board(i), lost};
    for (unsigned k = 0; k < Hop; k++)
      n.prime(k, lanes[i][k]);
  }
  unsigned gap = 0, changed = 0, firstEcho = 0, jump = 0;
  unsigned zeros = 0, longest = 0, start = 0, firstDry = 0;
  int previous = 0;
  for (unsigned k = 0; k < Slots; k++) {
    unsigned j = k % Ring;
    if (stale && k == Grant) {
      auto &w = lanes[A][j];
      w.set(Epoch, 0, 1);
      w.seal(A, k, 2);
    }
    for (unsigned i = 0; i < 3; i++)
      nodes[i].process(k, lanes[(i + 1) % 3][j], lanes[(i + 2) % 3][j],
                       lanes[i][(k + Hop) % Ring]);
    auto &a = nodes[A];
    if (capture && k >= Begin && k < End)
      assert(fwrite(a.out, sizeof(Block), 1, capture) == 1);
    for (unsigned f = 0; f < Frames; f++) {
      int v = a.out[f];
      if (lost == A) {
        clean[k][f] = v;
        dry[k][f] = a.history.at(k - Hop)[f];
      }
      unsigned frame = k * Frames + f;
      if (k >= Cut && k < 2100) {
        zeros = v ? 0 : zeros + 1;
        if (zeros > longest) {
          longest = zeros;
          start = frame + 1 - zeros;
        }
        if (!firstDry && a.history.at(k)[f])
          firstDry = frame;
      }
      if (lost == B && k >= Cut && k < 1912 + Hop)
        assert(!a.history.at(k)[f]);
      if (lost == C) {
        int expected =
            k < Cut || (!stale && k >= Wet)
                ? dry[k][f] + (k >= Delay && (k < Cut || k >= Return + Delay)
                                   ? dry[k - Delay][f] * 9 / 16
                                   : 0)
                : dry[k][f];
        assert(v == pcm(expected));
        if (k >= Wet && !firstEcho && v != dry[k][f])
          firstEcho = k * Frames + f;
      }
      if (k == Cut && !f)
        jump = std::abs(v - previous);
      previous = v;
      if (k >= Cut && !v && clean[k][f])
        gap++;
      changed += v != clean[k][f];
    }
  }
  auto &a = nodes[A];
  auto &b = nodes[B];
  assert(!b.held && b.attacks == (lost == B ? 23 : 24));
  assert(a.misses == (stale ? Slots - Cut : lost == A ? 0 : Return - Cut));
  if (lost == C)
    assert(a.restored == (stale ? 0 : Wet));
  if (lost == B)
    assert(firstDry / Frames == 1912 + Hop && b.releases == 23 &&
           a.resumed == Return);
  printf("longestSilence=%u start=%u nextDry=%u ", longest, start, firstDry);
  printf("loss=%c stale=%d missing=%u first=%u resumed=%u wet=%u "
         "repeatFrame=%u attacks=%u offs=%u held=%u changed=%u "
         "zeroAgainstNonzero=%u cutStep=%u\n",
         lost == A ? '-' : 'A' + lost, stale, a.misses, a.first, a.resumed,
         a.restored, firstEcho, b.attacks, b.releases, b.held, changed, gap,
         jump);
}
int main(int argc, char **argv) {
  run(A);
  FILE *file = argc > 1 ? fopen(argv[argc - 1], "wb") : nullptr;
  assert(argc == 1 || file);
  run(C, false, file);
  if (file)
    fclose(file);
  run(C, true);
  run(B);
}
