#include "preflight.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace mm159;
constexpr auto ok = Status::ok;
template <class R> void on(R &r, uint8_t s, uint8_t key) {
  assert(r.send({r.frame(), s, 0x90, key, 99}) == ok);
}
template <class R> void off(R &r, uint8_t s, uint8_t key) {
  assert(r.send({r.frame(), s, 0x80, key, 0}) == ok);
}
template <class R> void silence(R &r) {
  for (int i = 0; i < 200; i++) {
    auto x = r.tick();
    assert(!x.left && !x.right);
  }
}
void allocation() {
  Rack<4, 3> p;
  assert(preflight(p));
  assert(p.assigned(1) == Sound::External);
  p.disable(1);
  assert(p.enable(1) == Status::unavailable);
  assert(p.load(1, Sound::Brass) == ok);
  p.disable(1);
  assert(p.enable(1) == ok && p.applied(1)->voice.kind == FM5);
  assert(p.send({p.frame() + 1, 1, 0x90, 60, 99}) == Status::time);
  assert(p.send({p.frame(), 0, 0x90, 60, 99}) == Status::invalid);
  assert(p.send({p.frame(), 1, 0xc0, 127, 0}) == Status::unavailable);
  assert(p.send({p.frame(), 1, 0xd0, 60, 0}) == Status::unsupported);
  assert(p.select(1, *stock(Sound::Script), Mode::single) == ok);
  assert(!p.applied(3) && !p.applied(10));
  assert(p.send({p.frame(), 10, 0x90, 60, 90}) == Status::disabled);
  assert(p.enable(10) == ok && !p.applied(1));
  on(p, 10, 60);
  off(p, 10, 60);
  assert(!p.voices()[0].release);
  p.panic();
  Rack<2, 3> q;
  assert(q.configure(1, 1, 1) == ok && q.configure(2, 1, 1) == ok && q.enable(2) == ok);
  on(q, 1, 60);
  on(q, 2, 61);
  auto v = q.voices()[1].id;
  on(q, 1, 60);
  off(q, 1, 60);
  assert(!q.voices()[0].release && q.voices()[1].id == v);
  off(q, 1, 60);
  assert(q.voices()[0].release);
  assert(q.configure(1, 0, 2) == ok && q.configure(2, 0, 2) == ok);
  on(q, 2, 63);
  assert(q.voices()[0].key == 63 && q.voices()[1].id == v);
  on(q, 1, 64);
  assert(q.voices()[1].key == 64);
  off(q, 2, 61);
  assert(!q.voices()[1].release);
  assert(q.configure(1, 1, 2) == ok);
  on(q, 2, 65);
  on(q, 2, 67);
  assert(q.voices()[1].key == 64);
  q.panic();
  on(q, 1, 65);
  on(q, 1, 65);
  assert(q.configure(1, 1, 1) == Status::voices && q.layout()[0].limit == 2);
  assert(q.send({0, 1, 0xb0, 64, 127}) == ok);
  off(q, 1, 65);
  off(q, 1, 65);
  assert(!q.voices()[0].release && !q.voices()[1].release);
  assert(q.send({0, 1, 0xb0, 64, 0}) == ok);
  assert(q.voices()[0].release && q.voices()[1].release);
  q.panic();
  silence(q);
  std::puts(
      "fixed, shared, hybrid, single, pedal, FIFO, late release, disable and recovery passed");
}
void reject() {
  Rack<4, 2> a, b;
  for (auto r : {&a, &b}) {
    assert(r->load(1, Sound::Velvet) == ok && r->enable(10) == ok);
    on(*r, 1, 50);
    on(*r, 10, 36);
  }
  for (int i = 0; i < 10000; i++) {
    if (i == 201) {
      auto p = *stock(Sound::Cascade);
      assert(a.load(1, Sound::Script) == Status::draining);
      assert(a.enable(3) == Status::memory);
      assert(a.load(1, &p, sizeof(p) - 1) == Status::malformed);
      p.insert[1].code[1].a = 90;
      assert(a.select(1, p, Mode::single) == Status::malformed && a.applied(10));
      p = *stock(Sound::Script);
      p.voice.code[0].id = 16;
      assert(a.load(1, p) == Status::unsupported);
      p = *stock(Sound::Hybrid);
      p.voice.code[0].c = 17;
      assert(a.load(1, p) == Status::malformed);
    }
    if (i == 4700)
      for (auto r : {&a, &b}) {
        off(*r, 1, 50);
        off(*r, 10, 36);
      }
    auto x = a.tick(), y = b.tick();
    assert(x.left == y.left && x.right == y.right);
  }
  silence(a);
  assert(a.load(1, Sound::Cascade) == ok);
  on(a, 1, 40);
  for (int i = 0; i < 512; i++)
    a.tick();
  a.releaseSlot(1);
  assert(a.voices()[0].release);
  a.releaseSlot(1, true);
  silence(a);
  std::puts("six refusals under held notes vs unedited control: 10000 stereo frames exact");
}
void compare() {
  // Compare the entire old note, including insert history and release,
  // with an unswapped control. Fill the second page and keep it idle.
  Rack<3, 2> a, b;
  for (auto p : {&a, &b}) {
    assert(p->load(1, Sound::Cascade) == ok);
    on(*p, 1, 62);
  }
  for (int i = 0; i < 9100; i++) {
    if (i == 400) {
      assert(a.load(1, Sound::Brass) == ok);
      assert(a.send({400, 1, 0xb0, 74, 127}) == ok);
    }
    if (i == 4600) {
      off(a, 1, 62);
      off(b, 1, 62);
    }
    auto x = a.tick(), y = b.tick();
    assert(x.left == y.left && x.right == y.right);
  }
  assert(a.demand().pages == 1 && a.assigned(1) == Sound::Brass);
  silence(a);
  std::puts("retired Cascade chain including release vs unswapped: 9100 stereo frames exact");
  uint32_t hashes[7]{};
  for (unsigned i = 0; i < 7; i++) {
    Rack<4, 2> r;
    auto sound = Sound(i);
    assert(r.load(1, sound) == ok);
    on(r, 1, 60);
    on(r, 1, 67);
    int peak = 0;
    uint32_t h = 2166136261u;
    double energy = 0;
    for (int j = 0; j < 16384; j++) {
      if (j == 10000) {
        off(r, 1, 60);
        off(r, 1, 67);
      }
      auto s = r.tick();
      for (auto x : {s.left, s.right}) {
        peak = std::max(peak, std::abs(int(x)));
        energy += double(x) * x;
        h = (h ^ uint16_t(x)) * 16777619u;
      }
    }
    silence(r);
    assert(peak > 400 && peak < 32000 && energy > 1e8);
    hashes[i] = h;
    std::printf("%-10s peak %d RMS %.2f hash %08x\n", name(sound), peak, std::sqrt(energy / 32768),
                h);
  }
  assert(hashes[0] == hashes[1] && hashes[0] == hashes[6]);
  for (unsigned i = 2; i < 6; i++)
    for (unsigned j = 0; j < i; j++)
      assert(hashes[i] != hashes[j]);
}
void programs() {
  auto p = *stock(Sound::Cascade);
  Insert vm, native, drive;
  assert(vm.load(p.insert[1]) == ok && drive.load(p.insert[0]) == ok);
  assert(native.load(stock(Sound::Kit)->insert[0]) == ok);
  assert(vm.load(p.voice) == ok); // no input needed by a generator
  assert(vm.load(p.insert[1]) == ok);
  assert(vm.load(stock(Sound::Tines)->voice) == Status::unavailable);
  int orderDelta = 0;
  for (int i = 0; i < 300; i++) {
    Sample x = i == 0 ? 12000 : 0;
    auto low = native.tick(x, 35);
    assert(vm.tick(x, 35) == low);
    if (!i)
      assert(low > 0 && low < x);
  }
  Insert left, right;
  assert(left.load(p.insert[1]) == ok && right.load(p.insert[1]) == ok);
  for (int i = 0; i < 300; i++) {
    Sample x = i < 100 ? 26000 : 0;
    orderDelta += std::abs(left.tick(drive.tick(x, 110), 12) - drive.tick(right.tick(x, 12), 110));
  }
  assert(orderDelta > 1000);
  // Transfer changed instruction bytes, not just a catalog number.
  auto alt = p.insert[1];
  alt.code[2].id = 2; // MUL -> ADD
  assert(vm.load(alt) == ok && vm.tick(600, 32) != native.tick(600, 32));
  std::printf(
      "native vs VM pole impulse exact, insert order absolute delta %d, custom VM hook passed\n",
      orderDelta);
  // Sweep each byte of a valid record. Execute accepted variants under ASan/UBSan.
  unsigned accepted = 0;
  Rack<1, 1> r;
  for (unsigned i = 0; i < sizeof p; i++)
    for (auto x : {0, 1, 21, 65, 66, 127, 128, 131, 132, 255}) {
      Patch trial = p;
      reinterpret_cast<unsigned char *>(&trial)[i] = uint8_t(x);
      auto s = r.load(1, &trial, sizeof trial);
      if (s == ok) {
        on(r, 1, 62);
        r.tick();
        r.tick();
        ++accepted;
        r.panic();
      }
    }
  assert(accepted && accepted < sizeof(p) * 10);
  std::printf("%zu mutated records checked, %u accepted and executed\n", sizeof(p) * 10, accepted);
}
int main() {
  allocation();
  reject();
  compare();
  programs();
}
