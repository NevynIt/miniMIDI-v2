#include "walk.hpp"
#include <cassert>
#include <cstdio>
using namespace atlas;
namespace {
void exercise() {
  mm::Library files;
  mm::Station station(files);
  auto &s = station.synth;
  assert(boot(station));
  Surface d(station);
  assert(d.configure(Policy::Live));
  Capture c;
  unsigned k2 = 0, pcs = 0;
  for (unsigned b = 0; b < blocks; b++) {
    performance(b, [&](Midi m) {
      ++pcs;
      if (m.cable == 1 && m.status == 176 && m.data == 49) ++k2;
      deliver(d, m, b);
    });
    auto f = d.feedback();
    if (b % 300 == 91) assert(f.choosing && f.keys == 6);
    if (b % 300 == 98) assert(!f.choosing && f.page == 1 - (b / 300) % 2 && f.keys == 6);
    if (b % 300 == 220) assert(f.sustained && f.keys == 6);
    if (b % 300 == 240) assert(!f.sustained && !f.keys);
    c.render(station);
  }
  assert(d.switches == 12 && k2 == 1200 && d.calls() == 1044 && d.starts == 72 && d.releases == 72 &&
         pcs == 1884);
  assert(!s.faults && c.nonzero == blocks && c.hash == 0x739dbc3c);
  // A D3 from the keyboard must survive the end of Atlas's own D3.
  d.panic();
  d.resume();
  d.midi(0, 144, 50, 95, 4900);
  for (int i = 0; i < 114; i++)
    c.render(station);
  assert(s.active() == 2);
  d.midi(0, 128, 50, 0, 5060);
  assert(s.active() == 1);
  d.panic();
  d.resume();
  d.midi(0, 144, 50, 95, 5100);
  c.render(station);
  d.midi(0, 128, 50, 0, 5101);
  assert(s.active() == 1);
}
void isolates() {
  mm::Library files;
  mm::Station s(files);
  assert(boot(s));
  Surface d(s);
  assert(d.configure(Policy::Live));
  auto shell = [&](mm::View text) {
    assert(s.exec(0, text, mm::Mode::Shell));
    for (unsigned i = 0; s.busy() && i < 200; i++)
      s.step(s.now + 1);
    assert(!s.busy());
    d.refresh();
    return s.take(0);
  };
  assert(shell("x=71; mm.dsp.set('blend', 32/127)").empty());
  auto send = [&](Midi m) { deliver(d, m, 0); };
  auto &p = d.pages[space];
  auto &other = d.pages[voice];
  auto peer = other.job.get();
  choose(space, send);
  assert(d.feedback().lamp == 2);
  auto old = d.feedback();
  assert(d.install(space, Policy::Live, mm::asset("runaway.lua")));
  send({0, 144, 71, 95});
  send({1, 176, 49, 1});
  assert(p.fault == Fault::Limit && !p.job && peer == other.job.get());
  assert(d.feedback().revision == old.revision && d.feedback().keys == 1);
  assert(shell("print(x,mm.dsp.get('blend')>0)") == "71\ttrue\n");
  s.line(1, ":status");
  assert(s.take(1).find("Lua ") == 0);
  send({0, 128, 71, 0});
  assert(!d.feedback().keys && !s.synth.active());
  s.line(0, "exit");
  s.take(0);
  // Emergency controls from a peer must also clear the surface and sustain.
  for (int kind = 0; kind < 3; ++kind) {
    send({0, 144, 71, 95});
    send({0, 176, 64, 127});
    send({0, 128, 71, 0});
    assert(d.feedback().sustained && d.feedback().keys);
    if (!kind) {
      s.line(1, ":panic");
      assert(s.take(1) == "silenced\n");
    } else {
      assert(shell(kind == 1 ? "mm.panic()" : "mm.midi.send(1,176,123,0)").empty());
      s.line(0, "exit");
      s.take(0);
    }
    assert(d.feedback().stopped && !d.feedback().keys && !d.feedback().sustained);
    assert(!s.synth.active() && !s.synth.live.count && other.job.get() == peer);
    s.line(1, ":resume");
    assert(s.take(1) == "resumed\n" && s.synth.live.count == 32 && !d.feedback().stopped);
  }
  // A guest cannot use console globals, allocate without limit or replace
  // the committed lamp with an invalid result.
  const std::string prefix =
      "return {main='blend',motion='feedback',pads={0,16,32,48,64,80,104,127},turn=function(v,d) ";
  auto bad = [&](const char *body, Fault error) {
    assert(d.install(space, Policy::Live, prefix + body + " end}"));
    auto prev = d.feedback();
    send({1, 176, 49, 1});
    auto after = d.feedback();
    assert(p.fault == error && !p.job && prev.revision == after.revision && prev.lamp == after.lamp);
    assert(peer == other.job.get());
  };
  bad("return mm.dsp.get('blend')", Fault::Callback);
  bad("return 'wrong'", Fault::Result);
  bad("local s='xxxxxxxx' for i=1,16 do s=s..s end return v", Fault::Memory);
  assert(!d.install(space, Policy::Live, "while true do end") && p.fault == Fault::Limit);
  assert(!d.install(space, Policy::Live, "return {}") && p.fault == Fault::Install);
  assert(!d.install(space, Policy::Live, "bad ...") && p.fault == Fault::Install);
  assert(!d.install(space, Policy::Live, std::string(2049, 'a')));
  // A fresh mapping can change the primary parameter. Verify saturation and
  // an out-of-band edit from the console after the callback returns.
  assert(d.install(
      space, Policy::Live,
      "return {main='feedback',motion='blend',pads={0,16,32,48,64,80,104,127},turn=function(v,d) return "
      "300 end}"));
  send({1, 176, 49, 1});
  assert(d.feedback().value[1] == 127 && d.feedback().lamp == -1);
  assert(shell("mm.dsp.set('feedback', 80/127)").empty() && d.feedback().lamp == 5);
  s.line(0, "exit");
  s.take(0);
  for (int i = 0; i < 100; i++) {
    assert(d.configure(Policy::Dormant));
    assert(s.synth.memory.lua + s.synth.memory.contexts + s.synth.memory.stack == 0 && !s.openMask);
    assert(d.configure(Policy::Live));
  }
  d.panic();
  assert(d.configure(Policy::Native) && s.openMask == 0);
  // Force setup allocation failures at different phases. A key release
  // cannot depend on the success of the optional Lua allocation.
  d.resume();
  for (int n = 0; n < 128; n++) {
    send({0, 144, 71, 95});
    s.limits.failAfter = n;
    d.install(space, Policy::Live);
    s.limits.failAfter = -1;
    send({0, 128, 71, 0});
    assert(d.configure(Policy::Native) && s.openMask == 0 && !s.synth.active());
    assert(!s.synth.memory.lua && !s.synth.memory.contexts);
  }
}
void recovery() {
  mm::Library fs;
  mm::Station s(fs);
  assert(boot(s));
  Surface d(s);
  assert(d.configure(Policy::Dormant));
  Capture c;
  puts("step,action,frame,page,revision,gain,blend,feedback,lamp,keys,pedal,voices,calls,timeouts,pages,"
       "stopped,nonzero_blocks,pcm_fnv");
  const char *names[] = {"hold-B4",       "choose-Space-pad5", "Voice-peer-CC1",    "return-Space",
                         "live-K2",       "runaway-K2",        "direct-K2-release", "Voice-still-live",
                         "sustain-Space", "runaway-Panic",     "resume-recover",    "close-Lua"};
  for (unsigned i = 0; i < std::size(names); i++) {
    assert(walk(d, i, s.synth.blocks));
    auto f = d.feedback();
    auto &p = d.pages[space];
    switch (i) {
    case 0:
      assert(f.keys == 1 && f.page == voice && f.lamp == 4);
      break;
    case 1:
      assert(f.keys == 1 && f.page == space && f.lamp == 5 && f.value[1] == 80);
      break;
    case 2:
      assert(f.keys == 1 && f.page == voice && f.lamp == 4 && f.value[1] == 32);
      break;
    case 3:
      assert(f.keys == 1 && f.page == space && f.lamp == 2);
      break;
    case 4:
      assert(f.keys == 1 && f.value[2] == 63 && d.calls() == 1);
      break;
    case 5:
      assert(f.keys == 1 && f.value[2] == 63 && f.lamp == 2 && p.fault == Fault::Limit &&
             p.failures == 1 && !p.job);
      break;
    case 6:
      assert(f.keys == 0 && f.value[2] == 64 && d.releases == 1);
      break;
    case 7:
      assert(f.value[1] == 33 && d.pages[voice].calls == 1);
      break;
    case 8:
      assert(f.sustained && f.keys == 1 && f.lamp == -1);
      break;
    case 9:
      assert(f.stopped && !f.sustained && f.keys == 0 && p.failures == 2 && d.starts == d.releases);
      break;
    case 10:
      assert(!f.stopped && p.enabled && f.value[2] == 63);
      break;
    case 11:
      assert(!s.openMask && !s.synth.memory.lua && !s.synth.memory.contexts);
      break;
    }
    unsigned prior = c.nonzero;
    for (int n = 0; n < 150; n++)
      c.render(s);
    assert(c.nonzero - prior == (i == 9 ? 0u : 150u));
    assert(!s.synth.faults);
    printf("%u,%s,%u,%s,%u,%d,%d,%d,%d,%u,%d,%u,%u,%u,%u,%d,%u,%08x\n", i, names[i], i * 150 * 64,
           f.page ? "Space" : "Voice", f.revision, f.value[0], f.value[1], f.value[2], f.lamp, f.keys,
           f.sustained, s.synth.active(), d.calls(), p.failures, !!d.pages[0].job + !!p.job, f.stopped,
           c.nonzero - prior, c.hash);
  }
}
} // namespace
int main(int argc, char **argv) {
#ifndef __EMSCRIPTEN__
  if (argc > 1) return measure(argc, argv);
#else
  (void)argc;
  (void)argv;
#endif
  exercise();
  isolates();
  recovery();
}
