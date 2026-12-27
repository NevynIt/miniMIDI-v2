#include "voice.hpp"
#include <cassert>
#include <cstdio>
using namespace voices;
struct Tick {
  struct Setup {
    Byte route;
  };
  struct Ports {
    MidiWindow &out;
  };
  static constexpr Work work{0, 0, 0, 0, 1, Entries::pb};
  static bool valid(Setup) { return true; }
  Result process(Setup s, Block, Ports p) {
    p.out.clear();
    return p.out.append(s.route, {248, 0, 0}, 31) == Delivery::ok
               ? Result::ok
               : Result::fault;
  }
};
// Publish only the latest block to an RR reader. No borrowed views escape.
struct Capture {
  struct Setup {
    MidiWindow *last;
  };
  struct Ports {
    const MidiWindow &in;
  };
  static constexpr Work work{0, 0, 0, 1, 0, Entries::both};
  bool changed = false;
  static bool valid(Setup s) { return s.last; }
  Result process(Setup s, Block, Ports p) {
    *s.last = p.in;
    changed = true;
    return Result::ok;
  }
  Result step(Setup) {
    if (!changed)
      return Result::idle;
    changed = false;
    return Result::ok;
  }
};
struct Recorder {
  struct Setup {
    Byte *storage;
  };
  struct Ports {
    const Pcm &in;
  };
  static constexpr Work work{0, 1, 0, 0, 0, Entries::pb};
  static bool valid(Setup s) { return s.storage; }
  Result process(Setup s, Block, Ports p) {
    for (int i = 0; i < 32; i++) {
      uint16_t x = p.in.sample[i];
      s.storage[i * 2] = Byte(x);
      s.storage[i * 2 + 1] = Byte(x >> 8);
    }
    return Result::ok;
  }
};
template <class P>
Result admit(Job<P> &j, typename P::Setup config, Work limit) {
  constexpr auto w = P::work;
  if (w.rate != limit.rate || w.voices > limit.voices ||
      w.audioIn > limit.audioIn || w.audioOut > limit.audioOut ||
      w.midiIn > limit.midiIn || w.midiOut > limit.midiOut ||
      (limit.entries != Entries::both && limit.entries != w.entries))
    return Result::invalid;
  return j.prepare(config);
}
int main() {
  constexpr Work limit{8, 1, 1, 1, 1, Entries::both};
  Job<Bank<8>> bank;
  Job<Bank<9>> tooMany;
  Job<Capture> listener;
  Job<Tick> gen;
  Job<Recorder> recorder;
  MidiWindow events{}, report{};
  Byte storage[64]{};
  assert(admit(bank, {&shared}, limit) == Result::ok);
  assert(admit(tooMany, {&shared}, limit) == Result::invalid);
  assert(admit(listener, {&report}, Tick::work) == Result::invalid);
  assert(admit(listener, {&report}, limit) == Result::ok);
  assert(admit(gen, {2}, limit) == Result::ok);
  assert(gen.pb(9, {events}) == Result::ok && events[0].offset == 31);
  while (events.room())
    assert(events.append(2, {248, 0, 0}, 31) == Delivery::ok);
  assert(listener.pb(9, {events}) == Result::ok);
  events.clear();
  assert(listener.rr() == Result::ok && report.size() == 51 &&
         listener.rr() == Result::idle);
  listener.stop();
  assert(listener.rr() == Result::stopped);
  assert(admit(listener, {nullptr}, limit) == Result::invalid);
  assert(admit(listener, {&report}, limit) == Result::ok);
  assert(listener.rr() == Result::idle);
  assert(admit(recorder, {storage}, limit) == Result::ok);
  Pcm pcm{{-32768, 32767}};
  assert(recorder.pb(9, {pcm}) == Result::ok && storage[1] == 128 &&
         storage[2] == 255);
  gen.stop();
  listener.stop();
  recorder.stop();
  bank.stop();
  puts("Tick at 31, Capture 51 then idle, external PCM16 LE, 8 accepted 9 "
       "refused");
}
