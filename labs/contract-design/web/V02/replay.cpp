#include "D10/final/contract.hpp"
#include "D12/final/contract.hpp"
#include "voice.hpp"
#include "voice213.hpp"
extern "C" {
#include "keys.h"
}
#include <cassert>
#include <cstdio>
using namespace voices;
using Mono = Job<Bank<1>>;
using Trio = Job<Bank<3>>;
using Eight = Job<Bank<8>>;
MINIMIDI_JOB_V1(one, Mono, pb)
MINIMIDI_JOB_V1(three, Trio, pb)
MINIMIDI_JOB_V1(eight, Eight, pb)

template <unsigned N> void check(Entry batch) {
  Dispatch<N, 1> each;
  Dispatch<N, N> all;
  assert(each.prepare() && all.prepare());
  Owner<N> x, y;
  keys249 ref[N]{};
  for (auto &k : ref) {
    k.tables = {shared.wave, shared.pitch};
    k.colour = 26;
    k.cutoff = 72;
  }
  for (unsigned b = 0; b < 72; b++) {
    MidiWindow w{};
    auto send = [&](int note, int v) {
      assert(w.append(0, {144, Byte(note), Byte(v)}) == Delivery::ok);
    };
    if (!b)
      for (unsigned j = 0; j < N; j++)
        send(48 + j, 80 + j);
    if (b == 2)
      send(72, 120);
    if (b == 3)
      send(48, 0);
    if (b == 4)
      send(N == 1 ? 72 : 49, 0);
    if (b == 5)
      send(77, 88);
    if (b == 6)
      for (auto &a : x.action)
        send(a.key, 0);
    assert(x.apply(w) && y.apply(w));
    if (b == 2 || b == 3)
      assert(x.action[0].key == 72 && !x.action[0].tail && x.steals == 1);
    if (b == 4)
      assert(x.action[N == 1 ? 0 : 1].tail);
    if (b == 5)
      assert(x.action[N == 1 ? 0 : 1].key == 77 && x.steals == 2);
    int32_t sum[32]{};
    for (unsigned i = 0; i < N; i++) {
      auto a = x.action[i];
      if (a.velocity) {
        note249 note{0, 0, 0, a.key, a.velocity, a.fresh, a.tail};
        fm249(&ref[i], &note, sum);
      }
    }
    assert(fwrite(x.action, 4, N, stdout) == N);
    Pcm u{}, v{};
    assert(each.run(one_pb, b, x.action, u) && all.run(batch, b, y.action, v));
    for (unsigned i = 0; i < 32; i++)
      assert(u.sample[i] == mm208_sat(sum[i]) && v.sample[i] == u.sample[i]);
    assert(fwrite(&u, 64, 1, stdout) == 1);
    x.retire();
    y.retire();
    for (unsigned i = 0; i < N; i++) {
      assert(x.slots.rank(i) == y.slots.rank(i));
      if (b >= 69)
        assert(!x.slots.rank(i));
    }
  }
  each.stop();
  all.stop();
  Pcm z{{123}};
  assert(!each.run(one_pb, 72, x.action, z) && !z.sample[0]);
  assert(each.prepare());
  each.stop();
}
int main() {
  using namespace minimidi::native;
  constexpr Target host{1, 1, 1};
  constexpr Symbol e[] = {{1, 1}};
  constexpr Import i[] = {{{1, 1}, true}};
  const Module mods[] = {{host, Binding::direct, e, {nullptr, 0}},
                         {host, Binding::context, {nullptr, 0}, i}};
  assert(native::check(host, mods) == Error::ok);
  assert(native::check(host, {mods + 1, 1}) == Error::missing);
  constexpr distributed::Reservation lanes[] = {{0, 1, 1}, {1, 1, 2}};
  static_assert(distributed::fits(3, lanes) && !distributed::fits(1, lanes));
  Voice213 old{};
  init213(&old);
  fw_midi on{144, 60, 100};
  fw_block block{{0, 48000, 32}, &on, 1};
  assert(pulse213(&old, &block) == 32 && old.level == 1024);
  block.count = 0;
  assert(pulse213(&old, &block) == 32 && old.level == 2048);
  on.b = 0;
  block.count = 1;
  assert(pulse213(&old, &block) == 32 && old.level == 2016);
  stop213(&old);
  Owner<3> o;
  MidiWindow w{};
  for (int j = 0; j < 51; j++)
    assert(w.append(0, {144, 64, 100}) == Delivery::ok);
  assert(o.apply(w) && o.debt[64] == 50);
  w.clear();
  for (int j = 0; j < 50; j++)
    assert(w.append(0, {128, 64, 0}) == Delivery::ok);
  assert(o.apply(w) && !o.action[0].tail);
  w.clear();
  assert(w.append(0, {128, 64, 0}) == Delivery::ok);
  assert(o.apply(w) && o.action[0].tail);
  ::check<1>(one_pb);
  ::check<3>(three_pb);
  ::check<8>(eight_pb);
}
