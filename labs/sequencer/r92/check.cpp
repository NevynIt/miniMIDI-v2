#include "relay.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace mini;
PlayedBar edge(unsigned i) {
  return {i * 100u, Tick(i) * bar, i, 125000};
}
void retention() {
  Memory<4> m;
  Phrase<4> copy;
  assert(!m.receive(0, 0, Midi::note(1)));
  m.begin(edge(0));
  for (int i = 0; i < 10; ++i)
    assert(m.receive(i, i, Midi::cc(7, i)));
  m.boundary(edge(1));
  assert(m.receive(100, bar, Midi::note(42)));
  assert(m.receive(100, bar, Midi::note(42, 0)));
  assert(m.receive(100, bar, Midi::note(42, 75)));
  assert(m.receive(101, bar, Midi::cc(11, 92)));
  for (unsigned i = 2; i < 8; ++i)
    m.boundary(edge(i));
  assert(m.keepEight(copy).status == Recovery::TooShort);
  m.boundary(edge(8));
  assert(m.keepEight(copy).lost == 10);
  m.boundary(edge(9));
  assert(m.keepEight(copy).status == Recovery::Ready);
  assert(m.overwritten() == 10 && copy.take.length() == 800);
  Phrase<3> small;
  assert(m.keepEight(small).status == Recovery::Full);
  unsigned count = 0;
  copy.replay(0, 1, [&](Frame f, Id id, Midi msg) {
    assert(!f && id == ++count && (id == 2 ? msg.off() : msg.on()));
  });
  assert(count == 3 && copy.take.row(3)->event.frame == 1);
  assert(m.receive(900, 9 * bar, Midi::note(42, 0)));
  assert(m.keepEight(copy).lost == 1 && copy.take.size() == 4);
  m.gap();
  assert(m.keepEight(copy).status == Recovery::Missing && copy.take.size() == 4);
  assert(!m.receive(901, 0, Midi::cc(64, 127)));
  m.begin(edge(0));
  for (unsigned i = 1; i < 9; ++i)
    m.boundary(edge(i));
  assert(m.keepEight(copy).status == Recovery::Ready && !copy.take.size());
  assert(!m.receive(799, 0, Midi::note(1)));
  assert(m.inspect().status == Recovery::Missing);
  m.begin(edge(0));
  m.boundary(edge(2));
  assert(m.inspect().status == Recovery::Missing);
}
void states() {
  Memory<32> m;
  Phrase<32> phrase;
  m.begin(edge(0));
  for (int s : {0, 1}) {
    assert(m.receive(0, 0, Midi::cc(64, 64, 3, s)));
    assert(m.receive(0, 0, Midi::note(60, 110, 3, s)));
    assert(m.receive(0, 0, Midi::note(60, 74, 3, s)));
    assert(m.receive(0, 0, Midi{147, 60, 0, uint8_t(s)}));
  }
  for (unsigned i = 1; i < 10; ++i)
    m.boundary(edge(i));
  assert(m.keepEight(phrase).status == Recovery::Ready);
  auto state = phrase.opening;
  assert(state.sustained.count == 2 && state.held.count == 2);
  assert(state.sustained.keys[0].midi.b == 110 && state.held.keys[0].midi.b == 74);
  auto send = [&](Midi msg) { state.observe(Gesture::midi({901, 0, msg, Port::Direct, 0, 0})); };
  send(Midi::cc(64, 0, 1, 0)); // wrong channel
  assert(state.sustained.count == 2);
  send(Midi::cc(64, 63, 3, 0));
  assert(state.sustained.count == 1 && state.sustained.keys[0].midi.source == 1);
  send(Midi::note(60, 0, 3, 0));
  assert(state.held.count == 1 && state.held.keys[0].midi.source == 1);
  assert(!m.receive(902, 1, Midi::note(65, 87, 0, 16)));
  assert(m.inspect().status == Recovery::Missing);
  m.begin(edge(0));
  for (int i = 0; i < 24; ++i)
    assert(m.receive(0, 0, Midi::note(i)));
  assert(!m.receive(1, 0, Midi::note(24)));
  assert(m.keepEight(phrase).status == Recovery::Missing);
  m.begin(edge(0));
  assert(m.receive(0, 0, Midi::cc(64, 127)));
  for (int i = 0; i <= 24; ++i) {
    assert(m.receive(0, 0, Midi::note(i)));
    assert(m.receive(0, 0, Midi::note(i, 0)) == (i < 24));
  }
  assert(m.inspect().status == Recovery::Missing);
}
relay::Rig rig;
relay::Recorder recorder;
relay::Phrase kept;
void integration() {
  using namespace relay;
  Config c;
  assert(capture(rig, c, nullptr));
  assert(rig.patch.ports() == 4 && rig.tap == patchbay::none);
  assert(capture(rig, c, &recorder));
  assert(!strcmp(rig.patch.portInfo(rig.tap).name, "Memory"));
  assert(rig.patch.portInfo(rig.tap).side == patchbay::Side::sink);
  auto w = recorder.keepEight(kept);
  assert(w.begin.frame == cut && w.end.frame == end && w.rows == 68);
  assert(recorder.writes() == 174 && recorder.overwritten() == 46);
  assert(rig.proof.monitor[Dial] == 12 && !rig.proof.arrived[Dial]);
  auto hash = rig.proof.digest;
  for (unsigned proof : {1, 2}) {
    c.control = proof;
    assert(capture(rig, c, &recorder));
    assert(rig.proof.arrived[Dial] == 0 && rig.proof.monitor[Dial] == (proof == 2 ? 4108u : 0u));
    assert(rig.proof.digest == hash && recorder.writes() == 174 && recorder.inspect().rows == 68);
  }
  patchbay::Block overrun;
  for (unsigned i = 0; i < patchbay::maxEvents + 1; ++i)
    overrun.push({0, 144, 60, 95, 0, 1});
  assert(!consume(overrun, 48, rig.clock, recorder, rig.proof));
  assert(recorder.keepEight(kept).status == Recovery::Missing && kept.take.size() == 68);
  std::printf("Memory %zu B, editable phrase %zu B, shared sequencer + patchbay rig %zu B\n",
              sizeof recorder, sizeof kept, sizeof rig);
}
int main() {
  retention();
  states();
  integration();
  puts("Wrap, ties, sustain by source/channel, full, gap, upstream loss, absent port and isolation "
       "passed.");
}
