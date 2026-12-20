#include "api.hpp"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace undertow;
namespace {
struct Change {
  unsigned at;
  unsigned v[11];
  int commit() const {
    return patch_take(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10]);
  }
};

void checks() {
  assert(!pull_take(1));
  assert(reset_take(3, 0) == -1 && reset_take(0, 2) == -1);
  assert(reset_take(0, 1) == 29);
  assert(!pull_take(0) && !pull_take(65));
  Change c{0, {1, 120, 1, 2, 117, 1, 3, 52, 1, 60, 1}};
  for (int i = 0; i < 11; ++i) {
    auto bad = c;
    bad.v[i] = 128;
    assert(bad.commit() == -1);
  }
  assert(c.commit() == 0 && pull_take(48) && c.commit() == 48);
  Follower f;
  for (int i = 0; i < 5000; ++i)
    assert(!f.tick(0));
  assert(f.tick(-32768) && f.level == 32767);
  for (int i = 0; i < 5000; ++i)
    assert(!f.tick(i % 2 ? 7600 : 7400));
  while (f.level > 0)
    assert(!f.tick(0));
  assert(f.tick(8000));
  Arp a;
  assert(!a.tick(0, 0, true).on && !a.tick(1, 60, false).on);
  assert(a.tick(2, 60, true).on == 60);
  auto change = a.tick(3, 62, true);
  assert(change.off == 60 && change.on == 69);
  assert(a.tick(5, 0, false).off == 69);
  assert(!a.tick(6, 0, true).on);
  // A single impulse excites every delay, then eventually decays to zero.
  Room room;
  unsigned first = 0, last = 0;
  for (unsigned i = 0; i < Rate * 3; ++i) {
    auto r = room.tick(i == 0 ? 16384 : 0);
    if (r.left || r.right) {
      if (!first)
        first = i;
      last = i;
    }
  }
  assert(first == 1543 && last > 24000 && last < Rate * 3 - 1);
  std::fprintf(stderr,
               "Checks passed. Room impulse first %u last %u. Row %zu Machine %zu Room %zu Echo "
               "%zu VM %zu Program %zu bytes.\n",
               first, last, sizeof(Row), sizeof(Machine), sizeof(Room), sizeof(Echo),
               sizeof(dsp::VM), sizeof(dsp::Program));
}
} // namespace

int main(int argc, char **) {
  if (argc > 1) {
    checks();
    return 0;
  }
  unsigned score, glide, width;
  if (std::scanf("%u%u%u", &score, &glide, &width) != 3 || width > MaxPull ||
      reset_take(score, glide) != int(sizeof(Row) / 2))
    return 1;
  std::vector<Change> changes;
  Change c{};
  while (std::scanf("%u", &c.at) == 1) {
    if (c.at >= End || (!changes.empty() && c.at <= changes.back().at))
      return 2;
    for (auto &v : c.v)
      if (std::scanf("%u", &v) != 1)
        return 2;
    changes.push_back(c);
  }
  unsigned pattern[] = {47, 48, 49, 1, 64, 32}, f = 0, i = 0, seq = 0;
  while (f < End) {
    if (i < changes.size() && changes[i].at == f) {
      if (changes[i].commit() != int(f))
        return 3;
      ++i;
    }
    unsigned next = i < changes.size() ? changes[i].at : End;
    auto n = std::min(next - f, width ? width : pattern[seq++ % std::size(pattern)]);
    auto *p = pull_take(n);
    if (!p || std::fwrite(p, sizeof(Row), n, stdout) != n)
      return 4;
    f += n;
  }
  return clipped() || pull_take(1) || i != changes.size() ? 5 : 0;
}
