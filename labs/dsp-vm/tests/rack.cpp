#include "dsp/recording.hpp"
#include <cstring>
#include <fstream>
#include <iostream>
#include <set>
using namespace dsp;
#define TEST(e)                                                                                    \
  do {                                                                                             \
    if (!(e)) {                                                                                    \
      std::cerr << __LINE__ << " failed: " << #e << "\n";                                          \
      std::exit(1);                                                                                \
    }                                                                                              \
  } while (false)
std::string read(const std::string &name) {
  std::ifstream f("examples/" + name);
  TEST(f.good());
  return {std::istreambuf_iterator<char>(f), {}};
}
void add(Rack &rack, const std::string &text) {
  if (!rack.add(text)) {
    std::cerr << rack.error << "\n";
    std::exit(1);
  }
}
void block(Rack &rack, std::initializer_list<Event> es) {
  TEST(rack.begin(64, nullptr, es));
  TEST(rack.run());
}
void testMusic() {
  Rack silent;
  add(silent, read("keys.rack"));
  Debugger idle(silent);
  Event note[] = {{30, Event::On, 1, 1, 55, 96}};
  TEST(idle.begin(64, nullptr, note));
  TEST(silent.frame == 0 && !silent.active());
  TEST(idle.drive(-1, 15, false) == Debugger::Count && silent.frame == 15);
  TEST(!silent.instruments[0].voices[0].mode);
  TEST(idle.drive(-1, 45, false) == Debugger::Count && silent.frame == 45);
  TEST(silent.instruments[0].voices[0].mode == Voice::Key);

  for (auto name : {"ensemble.rack", "keys.rack"}) {
    auto src = read(name);
    src.insert(src.find('\n'), " always");
    Rack always;
    add(always, src);
    block(always, {});
    for (auto &p : always.parts)
      TEST(!p.disabled && !p.asleep);
    block(always, {{0, Event::On, 1, 1, 60, 101}});
    TEST(always.output(0, 35) != 0);
    block(always, {{0, Event::Off, 1, 1, 60}});
    for (int n = 0; n < 350; n++)
      block(always, {});
    TEST(always.instruments[0].voices[0].mode == Voice::Idle);
    TEST(!always.parts.back().asleep);
  }
  Rack r;
  add(r, read("ensemble.rack"));
  TEST(r.parts.size() == 7);
  TEST(&r.parts[1].vm->program() == &r.parts[5].vm->program());
  block(
      r,
      {{4, Event::On, 1, 1, 60, 101}, {24, Event::Off, 1, 1, 60}, {24, Event::On, 1, 1, 60, 101}});
  auto &g = r.instruments[0];
  TEST(g.voices[0].mode == Voice::Tail && g.voices[1].mode == Voice::Key);
  TEST(r.shared[3][2] == 0 && r.shared[3][5] == encode(1));
  TEST(r.output(0, 3) == 0 && r.output(0, 35) != 0);
  block(r,
        {{0, Event::CC, 1, 1, 64, 127}, {0, Event::Off, 1, 1, 60}, {0, Event::On, 2, 1, 60, 102}});
  TEST(g.voices[1].mode == Voice::Pedal);
  block(r, {{0, Event::Disconnect, 2, 0}});
  TEST(g.voices[1].mode == Voice::Pedal && g.voices[2].mode == Voice::Idle);
  block(r, {{0, Event::CC, 1, 1, 64, 0}});
  for (int n = 0; n < 350; n++)
    block(r, {});
  TEST(r.parts[1].asleep && r.parts[2].asleep);
  block(r, {{0, Event::On, 1, 1, 48, 100},
            {0, Event::On, 1, 1, 50, 100},
            {0, Event::On, 1, 1, 52, 100},
            {0, Event::On, 1, 1, 54, 100},
            {0, Event::On, 1, 1, 56, 100},
            {0, Event::On, 1, 1, 58, 100},
            {0, Event::On, 1, 1, 60, 100}});
  TEST(g.voices[0].key == 60);
  block(r, {{0, Event::Off, 1, 1, 48}});
  TEST(g.voices[0].mode == Voice::Key);
  block(r, {{0, Event::Off, 1, 1, 54}, {1, Event::On, 1, 1, 62, 90}});
  TEST(g.voices[3].key == 62);
  std::vector<uint8_t> state, after, again;
  r.snapshot(state);
  block(r, {{6, Event::CC, 1, 1, 74, 51}});
  r.snapshot(after);
  TEST(r.restore(state));
  block(r, {{6, Event::CC, 1, 1, 74, 51}});
  r.snapshot(again);
  TEST(after == again);
  block(r, {{0, Event::Panic}});
  for (auto &v : g.voices)
    TEST(v.mode == Voice::Idle);
}
Sample addSampleExpected() { return dsp::add(scale(sine(0), encode(.45)), encode(.5)); }
void testBoundaries() {
  Rack r;
  add(r, read("modulator.rack"));
  Rack carrier;
  add(carrier, read("carrier.rack"));
  auto image = carrier.package();
  TEST(r.loadPackage(image));
  auto package = r.package();
  Rack copy;
  TEST(copy.loadPackage(package) && copy.package() == package);
  for (unsigned i = 0; i < package.size(); i += 13) {
    auto bad = package;
    bad[i] ^= 7;
    Rack x;
    TEST(!x.loadPackage(bad));
  }
  block(r, {});
  TEST(r.output(0, 1) > 0);
  Debugger d(copy);
  d.follow = {-1, 2, 0};
  d.stops.push_back({{-1, 2, 0}, -1, 7});
  TEST(d.begin(64, nullptr, {}));
  TEST(d.drive(-1, -1, true) == Debugger::Watchpoint);
  TEST(d.writer == 0 && d.pc == 6 && copy.frame == 0);
  TEST(copy.shared[2][0] == addSampleExpected());
  TEST(d.drive(-1, 1, false) == Debugger::Count && copy.frame == 1);
  TEST(d.drive(-1, -1, false) == Debugger::Boundary);
  for (int i = 0; i < 64; i++)
    TEST(copy.output(0, i) == r.output(0, i));
  TEST(copy.edit(-1, 2, 0, .7));
  TEST(!copy.edit(-1, 2, 1, .7));
  TEST(!copy.edit(0, -1, 67, 0));
  Rack constant;
  add(constant,
      "@part Writer - mute\n.shared bus b0 1\nsample:\n sel i0,bus\n mov out,0\n store i0,0\n ret");
  Debugger debug(constant);
  debug.stops.push_back({{-1, 0, 0}, -1, 8});
  TEST(debug.begin(2, nullptr, {}));
  TEST(debug.drive(-1, -1, true) == Debugger::Boundary);
  debug.stops.front().op = 7;
  TEST(debug.begin(2, nullptr, {}));
  TEST(debug.drive(-1, -1, true) == Debugger::Watchpoint);
  Rack t;
  add(t, read("track.rack"));
  float input[64] = {.5};
  const float *in[Channels] = {input};
  TEST(t.begin(64, in, {}));
  TEST(t.run(true));
  TEST(t.output(0, 1) > 0 && t.output(0, 1) == t.output(1, 1));
  TEST(t.parts[1].vm->trace().hook == Hook::Post);
  TEST(!t.add("@part Bad - mix\n.shared bus b1 7\nsample:\nret"));
}
void testFaults() {
  Rack r;
  add(r, "@part Crash - mute\n" + read("runaway.dsp") + "@part Test - mix\n" + read("click.dsp"));
  TEST(r.begin(8, nullptr, {}));
  TEST(!r.run(true) && r.current == 0 && !r.parts[0].disabled);
  TEST(r.run(false) && r.parts[0].disabled);
  TEST(r.output(0, 4) != 0);
  block(r, {});
  TEST(r.parts[0].vm->trace().steps == 0 && r.output(0, 4) != 0);
  Rack v;
  add(v, R"(@instrument Key 1 b5 0 oldest 0 0
@part Crash Key mute
.shared notes b5 3
attack:
 sel i0,notes
 lkp_arr i0,0
 jz out,bad
 ret
bad:
 lkp_arr i0,4
 ret
sample:
 ret
)");
  block(v, {{0, Event::On, 1, 1, 0, 100}});
  TEST(v.parts[0].disabled);
  block(v, {{0, Event::On, 1, 1, 1, 100}, {1, Event::Off, 1, 1, 0}});
  TEST(!v.parts[0].disabled && v.instruments[0].voices[0].key == 1);
}
void testCurves() {
  auto p = assemble(read("pluck.dsp"));
  TEST(p);
  VM v(std::move(p.program));
  std::set<Word> words;
  for (int k = 0; k < 128; k++) {
    TEST(v.midi(71, k));
    words.insert(v.state().r[13]);
    TEST(std::abs(v.value(13) - .05 * std::pow(200., k / 127.)) < 0.0004);
    TEST(std::abs(std::log(.001) / (48000 * std::log(v.factor(13))) / v.value(13) - 1) < .01);
  }
  TEST(words.size() == 128);
  auto custom =
      assemble(".table shape b0 0 0.125 1\n.param amount r5 0 1 0 mix 1 b0\nsample:\nret");
  TEST(custom);
  VM c(std::move(custom.program));
  TEST(c.midi(1, 63));
  TEST(c.value(5) < .13 && c.value(5) > .12);
  TEST(!assemble(".param t r5 0 1 0 gain 1 log\nsample:\nret"));
}
void testRecording() {
  Rack r;
  add(r, read("modulator.rack"));
  add(r, read("carrier.rack"));
  Recording t(r, 1, 65536);
  t.watches = {{-1, 2, 0}, {1, -1, 0}};
  for (int i = 0; i < 100; i++)
    TEST(t.capture(128, nullptr));
  TEST(t.size() > 1 && t.size() < 100 && t.used() <= 65536);
  TEST(t.seek(0, 0));
  TEST(t.fork({1, -1, 12}, 880));
  TEST(t.seek(1, -1, 1));
  TEST(r.output(0, 37) != t.block(1).audio[37]);
  TEST(t.seek(1, -1, 0));
  TEST(r.output(0, 37) == t.block(1).audio[37]);
}
void testNativeGroups() {
  for (auto program : {
       ".group bell r44 fm6\nsample:\nnative fm5, x, bell\nret",
       ".group s auto pole\nsample:\nnative fm1, x, s\nret",
       ".group s auto fm6\nsample:\nnative fm5, s.op1.level, s\nret",
       ".group s auto fm6\nsample:\nnative fm5, x, 0.1\nret",
       ".group s auto fm6\nsample:\nnative fm32, x, s.op2.phase\nret",
       ".group z auto vca\nsample:\nnative vca, z.target, z\nret",
       ".group bell auto unknown\nblock:\nret"})
    TEST(!assemble(program));
  auto group = assemble(".group bell r43 fm6\nsample:\nnative fm5, x, bell\nret");
  TEST(group && group.program.code[0].c == 43);
  auto &p = group.program;
  TEST(assemble(disassemble(p)) && p.regs[48].name == "bell_op2_level");
  p.code[0].c = 44;
  auto bad = save(p);
  TEST(!load(bad.data(),bad.size()));
  p.code[0].c = 43;
  p.regs[48].kind = "param";
  TEST(!validate(p).empty());
  auto small = assemble(".group t auto pole\n.group a auto vca\nblock:\n"
                        "mov t.amount, 0.5\nmov a.rise, 0.25\nmov a.target, 0.5\nret\n"
                        "sample:\nmov x, 0.5\nnative pole,x,t\nnative vca,x,a\nwrite 0,x\nret");
  TEST(small);
  VM synth(std::move(small.program));
  synth.begin(2);
  TEST(synth.run());
  TEST(synth.buffer(Output).data[0] == encode(0.0625));
  TEST(synth.buffer(Output).data[1] == encode(0.1875));
  for (auto route : {"fm5","fm1","fm32"}) {
    auto source = read("prism.rack");
    source.replace(source.find("native fm5") + 7,3,route);
    Rack a, b;
    add(a,source);
    auto bytes = a.package();
    TEST(b.loadPackage(bytes));
    Rack replay;
    add(replay,b.manifest());
    Event start[] = {{0,Event::On,1,1,57,99},{0,Event::On,5,1,65,112}};
    Event mid[] = {{9,Event::CC,1,1,74,89},{17,Event::Off,1,1,57},{39,Event::Off,5,1,65}};
    Sample monitor[64] = {encode(.4)};
    const Sample *lanes[Channels]={nullptr,nullptr,monitor};
    bool writesGroup = false;
    for (int i=0;i<130;++i) {
      std::span<const Event> ev;
      if (i==0) ev=start;
      if (i==6) ev=mid;
      TEST(a.begin(64,nullptr,ev,lanes) && b.begin(64,nullptr,ev,lanes));
      TEST(a.run());
      while (b.active()) {
        if (b.current==1 && !writesGroup) {
          auto &vm=*b.parts[1].vm;
          if(vm.program().code[vm.trace().pc].op==Op::native) {
            Rack::Write spans[9];
            TEST(b.destinations(spans)==9);
            TEST(spans[0].first==X && spans[6].first==15 && spans[8].first==20);
            writesGroup=true;
          }
        }
        b.step(true);
      }
      TEST(a.steps==b.steps && a.output(2,0)==float(decode(monitor[0])));
      for (int f=0;f<64;++f)
        TEST(a.output(0,f)==b.output(0,f) && a.output(0,f)==a.output(1,f));
      for(size_t j=0;j<a.parts.size();++j) {
        auto &va=*a.parts[j].vm, &vb=*b.parts[j].vm;
        TEST(!a.parts[j].disabled && va.state().r==vb.state().r);
        TEST(va.trace().cost==vb.trace().cost && va.trace().steps==vb.trace().steps);
      }
      if(i==2) TEST(a.output(0,39)!=0 && a.parts[1].vm->state().r[1]!=a.parts[2].vm->state().r[1]);
    }
    TEST(writesGroup && a.parts[1].asleep && a.parts[2].asleep);
    a.reset();
    block(a,{});
    TEST(a.output(0,32)==0 && a.instruments[0].held.empty());
  }
}
int main() {
  testNativeGroups();
  testRecording();
  testCurves();
  testMusic();
  testBoundaries();
  testFaults();
  std::cout << "Rack checks passed\n";
}
