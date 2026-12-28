#include "support.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace studio;
using Solo = Job<Player<1>>;
using Trio = Job<Player<3>>;
using Meter = Job<Polarity>;
MINIMIDI_JOB_V1(solo, Solo, pb)
MINIMIDI_JOB_V1(trio, Trio, pb)
MINIMIDI_JOB_V1(meter, Meter, both)

static void hit(MidiWindow &w, Byte key, unsigned frame, Byte velocity = 100) {
  assert(w.append(0, {0x90, key, velocity}, frame) == Delivery::ok);
}
int main() {
  Pcm tone{}, flip{}, a{}, b{}, mix{};
  for (auto &x : tone.sample)
    x = 127;
  for (auto &x : flip.sample)
    x = -127;
  Bank bank{&tone, &flip};
  constexpr Work budget{3, 2, 1, 1, 1, Entries::both};
  Solo one;
  Trio three;
  assert(admit(three, bank, Solo::work) == Result::invalid);
  assert(admit(three, bank, budget) == Result::ok);
  assert(admit(one, bank, budget) == Result::ok);
  MidiWindow notes{}, soft{};
  for (Byte k = 60; k < 64; ++k)
    hit(notes, k, k - 60);
  hit(notes, 60, 4, 0); // stolen
  hit(notes, 61, 5, 0);
  Job<Soften> limiter;
  assert(admit(limiter, {}, budget) == Result::ok);
  assert(limiter.pb(0, {notes, soft}) == Result::ok);
  assert(soft[0].message.b == 64 && soft[4].message.release());
  Solo::Ports ports{soft, a};
  assert(solo_pb(&one, 0, &ports) == 0);
  assert(three.pb(0, {soft, b}) == Result::ok);
  assert(a.sample[5] == 127 && b.sample[0] == 127 && b.sample[2] == 381 &&
         b.sample[4] == 381 && b.sample[5] == 254);
  Job<Blend> mixer;
  assert(admit(mixer, {}, budget) == Result::ok);
  assert(mixer.pb(0, {a, b, mix}) == Result::ok && mix.sample[2] == 254);
  Job<Echo> delay;
  static Pcm history[1500]{};
  assert(admit(delay, {history, 1501}, budget) == Result::invalid);
  assert(admit(delay, {history, 1500}, budget) == Result::ok);
  Pcm silent{}, wet{};
  for (unsigned i = 0; i <= 1500; ++i) {
    assert(delay.pb(i, {i ? silent : mix, wet}) == Result::ok);
    assert(wet.sample[2] == (i == 0 ? 254 : i == 1500 ? 127 : 0));
  }
  delay.stop();
  mixer.stop();
  limiter.stop();
  one.stop();
  three.stop();

  Job<Player<1, true>> kit;
  MidiWindow beat{};
  hit(beat, 60, 0);
  hit(beat, 60, 2);
  hit(beat, 61, 7);
  hit(beat, 60, 8, 0);
  assert(beat.append(0, {0xb0, 7, 32}, 10) == Delivery::ok);
  tone.sample[0] = 200;
  for (bool missing : {false, true}) {
    assert(admit(kit, {&tone, missing ? nullptr : &flip}, budget) ==
           Result::ok);
    assert(kit.pb(0, {beat, a}) == Result::ok);
    assert(a.sample[1] == 127 && a.sample[2] == 200 && a.sample[6] == 127 &&
           a.sample[7] == (missing ? 0 : -127) && a.sample[8] == a.sample[7] &&
           a.sample[10] == (missing ? 0 : -32));
    kit.stop();
  }
  tone.sample[0] = 127;
  Meter meter;
  std::int64_t reading = 0;
  assert(admit(meter, nullptr, budget) == Result::invalid);
  assert(admit(meter, &reading, budget) == Result::ok);
  assert(meter.rr() == Result::idle);
  assert(meter.pb(0, {tone, flip}) == Result::ok);
  assert(meter.rr() == Result::ok && reading == -516128);
  meter.stop();
  assert(meter.rr() == Result::stopped);
  assert(admit(meter, &reading, budget) == Result::ok);
  assert(meter.pb(1, {tone, tone}) == Result::ok);
  assert(meter.rr() == Result::ok && reading == 516128);
  meter.stop();
  a.sample[0] = 999;
  assert(one.pb(1, ports) == Result::stopped);
  discard(a);
  for (auto x : a.sample)
    assert(!x);
  assert(admit(one, bank, budget) == Result::ok);
  MidiWindow empty{};
  assert(one.pb(2, {empty, a}) == Result::ok && !a.sample[0]);
  one.stop();
  std::printf(
      "ok solo=%zu trio=%zu slots=%zu/%zu mixer=%zu echo=%zu meter=%zu\n",
      sizeof one, sizeof three, sizeof(Voices<1>), sizeof(Voices<3>),
      sizeof mixer, sizeof delay, sizeof meter);
}
