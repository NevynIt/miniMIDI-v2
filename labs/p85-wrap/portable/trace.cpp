// A plain-text replay driver. stdout is a deterministic contract test, not
// part of the player. The player itself only needs p85.hpp and profile.hpp.
#include "p85.hpp"
#include <cstdio>
#include <cstdlib>
using namespace p85;

static void sink(void *, const Event &e) {
  using K = Kind;
  if (e.kind == K::Refused) {
    std::fprintf(stderr, "refused %d at %llu\n", int(e.target), (unsigned long long)e.frame);
    std::abort();
  }
  std::printf("%llu ", (unsigned long long)e.frame);
  switch (e.kind) {
  case K::Drum:
  case K::Local:
    std::printf("note %d %d %d", e.target, e.pocketNote(), e.data2);
    break;
  case K::External:
    std::printf("midi %d %d %d", e.target, e.status, e.data1);
    if (e.length() == 3)
      std::printf(" %d", e.data2);
    break;
  case K::Record:
    std::printf("transport 93");
    break;
  case K::Sustain:
    std::printf("sustain %d", e.data2);
    break;
  case K::Step:
    std::printf("step %d", e.data1 == 255 ? -1 : e.data1);
    break;
  case K::Flash:
    std::printf("flash %d %d", e.data1, e.data2);
    break;
  case K::Pulse:
    std::printf("pulse %d", e.data1);
    break;
  default:
    std::abort();
  }
  std::puts("");
}

int main() {
  static Surface w(48000, sink);
  static Profile p;
  static Byte data[maxBytes];
  unsigned long long t;
  char op;
  int a, b, c;
  while (std::scanf("%llu %c %d %d %d", &t, &op, &a, &b, &c) == 5) {
    switch (op) {
    case 'X': {
      size_t size = save(w.profile(), data, maxBytes);
      if (!size)
        return 9;
      for (size_t j = 0; j < size; ++j)
        std::printf("%02x", data[j]);
      std::puts("");
      break;
    }
    case 'Y': {
      if (a <= 0 || unsigned(a) > maxBytes)
        return 10;
      for (int j = 0; j < a; ++j) {
        unsigned byte;
        if (std::scanf("%2x", &byte) != 1)
          return 11;
        data[j] = Byte(byte);
      }
      if (!load(p, data, a) || !w.attach(t, p))
        return 12;
      break;
    }
    case 'P':
      p.first = a;
      p.count = b;
      p.pedals = c;
      p.recordPedal = 1;
      p.lights = 1;
      p.scene.split = a < 60 && a + b > 60 ? 60 : a + b / 2;
      if (!w.attach(t, p))
        return 1;
      break;
    case 'I':
      if (!w.input(t, a, b, c))
        return 2;
      break;
    case 'C':
      if (!w.control(t, {Action(a), b}, c))
        return 3;
      break;
    case 'L':
      if (!w.latch(t, a))
        return 4;
      break;
    case 'R':
      if (!w.reset(t))
        return 5;
      break;
    case 'A':
      if (!w.advance(t))
        return 6;
      break;
    case 'B':
      w.lights(a);
      break;
    case 'M':
      p.enabled = a;
      if (!w.attach(t, p))
        return 8;
      break;
    case 'K': {
      auto k = w.key(a);
      std::printf("K %d %d %d %d %d %d %u\n", a, int(k.role.action), k.role.index, k.shift,
                  k.selected, k.recording, k.rgb);
      break;
    }
    case 'V': {
      const auto &m = w.mirror();
      std::printf("V %d %d %d %d %d %d", m.note, m.velocity, m.channel, m.pedal[0], m.pedal[1],
                  m.pedal[2]);
      for (int n = w.profile().first; n < w.profile().first + w.profile().count; ++n) {
        auto k = w.key(n);
        std::printf(" %x.%d", k.rgb, k.held ? 1 : k.sustained ? 2 : 0);
      }
      std::puts("");
      break;
    }
    case 'S': {
      auto &profile = w.profile();
      auto &s = w.state();
      std::printf("S %d %d %d %d %d %d %d %d %d %u", s.hand, s.page, s.commands(), s.sustain,
                  s.drums, s.click, s.loops, profile.scene.split, profile.drumBase, profile.saved);
      for (auto &x : profile.scene.parts)
        std::printf(" %d %d %d %d %d %d %d %d", x.program, x.output, x.channel, x.bank, x.transpose,
                    x.scale, x.arp, x.slot);
      auto &b = profile.pulse;
      std::printf(" %d %d", b.tempo, b.count);
      for (int i = 0; i < b.count; ++i)
        std::printf(" %d", b.meters[i]);
      for (auto accent : b.accents)
        std::printf(" %d", accent);
      std::puts("");
      break;
    }
    default:
      return 7;
    }
  }
  return 0;
}
