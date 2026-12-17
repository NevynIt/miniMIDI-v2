#include "dsp/recording.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace dsp;
#define CHECK(test)                                                                                \
  do {                                                                                             \
    if (!(test)) {                                                                                 \
      std::cerr << __FILE__ << ":" << __LINE__ << " " #test "\n";                                  \
      std::exit(1);                                                                                \
    }                                                                                              \
  } while (0)
static std::string read(const char *path) {
  std::ifstream in(path);
  CHECK(in);
  return {std::istreambuf_iterator<char>(in), {}};
}
static void build(Rack &r, const std::string &text) {
  if (!r.add(text)) {
    std::cerr << r.error << "\n";
    std::exit(1);
  }
  Rack copy;
  auto bytes = r.package();
  CHECK(copy.loadPackage(bytes) && bytes == copy.package());
  Rack again;
  CHECK(again.add(copy.manifest()));
  CHECK(again.manifest() == copy.manifest());
}
static Event key(int pitch, bool down = true, int frame = 0) {
  return {frame, down ? Event::On : Event::Off, 1, 1, pitch, down ? 96 : 0};
}
static MidiBuffer &render(Rack &r, std::initializer_list<Event> events = {}, int size = 48) {
  CHECK(r.begin(size, nullptr, events) && r.run());
  CHECK(!r.parts[0].disabled);
  return r.parts[0].vm->outgoing;
}
static void expect(MidiBuffer &out, std::initializer_list<int> notes) {
  CHECK(out.count == notes.size());
  unsigned j = 0;
  for (auto k : notes) {
    auto m = out.get(j++);
    CHECK(m.valid(1) && m.channel() == 1 && (k > 0 ? m.attack() : m.release()) &&
          m.data1 == std::abs(k));
  }
}
static void harmony() {
  Rack r;
  build(r, read("examples/harmony.rack"));
  expect(render(r, {key(60)}), {62, 66, 69});
  CHECK(r.instruments[0].voices[0].key == 62 && r.instruments[0].held.size() == 3);
  CHECK(r.output(0, 30) != 0);
  expect(render(r), {});
  expect(render(r, {{0, Event::CC, 1, 1, 1, 127}}), {-66, 65});
  expect(render(r, {key(60, false)}), {-62, -65, -69});
  r.reset();
  for (int first : {60, 67}) {
    expect(render(r, {key(60)}), {62, 66, 69});
    expect(render(r, {key(67)}), {73, 76});
    if (first == 60) {
      expect(render(r, {key(60, false)}), {-62, -66});
      expect(render(r, {key(67, false)}), {-69, -73, -76});
    } else {
      expect(render(r, {key(67, false)}), {-73, -76});
      expect(render(r, {key(60, false)}), {-62, -66, -69});
    }
  }
  expect(render(r, {key(60), key(60, false, 24), key(60, true, 24)}),
         {62, 66, 69, -62, -66, -69, 62, 66, 69});
  CHECK(r.instruments[0].held.size() == 3);
  std::vector<uint8_t> checkpoint;
  r.snapshot(checkpoint);
  expect(render(r, {key(60, false)}), {-62, -66, -69});
  CHECK(r.restore(checkpoint));
  expect(render(r, {key(60, false)}), {-62, -66, -69});

  // Keep the other chord in the same eight-key range active. Duplicate
  // attacks and unmatched releases must leave the occupancy count alone.
  r.reset();
  Event minor{0, Event::CC, 1, 1, 1, 127};
  expect(render(r, {key(60), key(62)}), {62, 66, 69, 64, 68, 71});
  expect(render(r, {key(60), key(61, false)}), {});
  expect(render(r, {key(60, false)}), {-62, -66, -69});
  expect(render(r, {minor}), {-68, 67});
  expect(render(r, {key(62, false)}), {-64, -67, -71});
  CHECK(fromWord(0) == r.parts[0].vm->buffer(4).data[7]);
  // Opposite ends of the keyboard. Ignore out-of-range generated notes.
  r.reset();
  expect(render(r, {key(120), key(0), key(127)}), {122, 126, 2, 6, 9});
  expect(render(r, {minor}), {-6, 5, -126, 125});
  expect(render(r, {key(0, false), key(120, false), key(127, false)}), {-2, -5, -9, -122, -125});
}
static void records() {
  Rack r;
  build(r, R"(@part Copy - mute
.in midi keys
.in midi controls
.out midi bass
.out midi lights
.group m auto midi
.index dest auto 1
.index count auto 0
block:
  each m, *
    lit dest, m.port
    emit dest, m
  end
  each m, keys, release
    inc count
  end
  ret
)");
  std::vector<Event> list;
  for (int status = 128; status <= 255; status++) {
    int len = midiLength(status);
    if (!len)
      continue;
    int a = len > 1 ? 127 : 0;
    list.push_back({int(list.size() / 4), Event::Raw, 1, 1, a, 0, double(status)});
  }
  CHECK(r.begin(64, nullptr, list) && r.run());
  auto &vm = *r.parts[0].vm;
  CHECK(vm.incoming.count == 64 && vm.incoming.dropped == list.size() - 64);
  for (unsigned i = 0; i < 64; i++)
    for (int w = 0; w < 4; w++)
      CHECK(vm.incoming.word(4 * i + w) == vm.outgoing.word(4 * i + w));
  CHECK(vm.state().r[10] == 32);
  CHECK(r.begin(64, nullptr, {list.data() + 64, list.size() - 64}) && r.run());
  for (unsigned i = 0; i < list.size() - 64; i++) {
    auto output = vm.outgoing.get(i);
    CHECK(output.valid(2) && output.status == list[i + 64].value &&
          output.time == list[i + 64].frame);
  }
  auto &out = render(r, {{0, Event::CC, 2, 1, 74, 127}, key(60)});
  CHECK(out.get(0).port == 2 && out.get(1).port == 1);
  CHECK(out.get(0).data2 == 127 && out.get(1).data1 == 60);
  CHECK(!assemble(".in midi a\n.out audio b\nblock:\nread r0,a\nret"));
  CHECK(!assemble(".in midi a\n.group m auto midi\nblock:\neach m,a\nret"));
  CHECK(!assemble(".out midi a\nblock:\nmake r60,note_on,1\nret"));
  CHECK(!assemble(".out midi a\n.param hi r4 0 1 0 level -\nblock:\nmake r0,note_on,1\nret"));
  CHECK(!assemble(".io 0 0\nblock:\nwrite 0,0\nret"));
}
static void isolation() {
  Rack r;
  build(r, R"(@part Trio - mute
.out midi dest
.capacity 3
.group m auto midi
block:
  make m,note_on,1
  lit m.key,D4
  lit m.velocity,100
  emit dest,m
  lit m.key,Fs4
  emit 5,m
  lit m.key,69
  emit dest,m
  emit dest,m
  mpoke 0,16528
  mroom r10
  mfailed r11
  ret
@part Follow - mute
.in midi keys
.out midi copy
.group msg auto midi
block:
  each msg,keys
    emit copy,msg
  end
  ret
@route Trio.dest Follow.keys
)");
  auto &out = render(r);
  CHECK(out.count == 3 && out.dropped == 1 && out.get(0).data1 == 64 && !out.get(1).valid(1));
  CHECK(out.origins[0].original.data1 == 62 && out.origins[0].edit > out.origins[0].step);
  CHECK(r.parts[0].vm->state().r[10] == 0 && r.parts[0].vm->state().r[11] == 1);
  expect(r.parts[1].vm->outgoing, {64, 69});
  Rack bad;
  build(bad, R"(@part Broken - mute
.out midi result
.shared flag b1 1
.group m auto midi
block:
  sel i0,flag
  mov out,1
  store i0,0
  make m,start,0
  emit result,m
  mpoke 4,0
  ret
@part Safe - mute
.io 0 0
block:
  action 7
  ret
)");
  CHECK(bad.begin(48, nullptr) && bad.run());
  CHECK(bad.parts[0].disabled && !bad.parts[0].vm->outgoing.count);
  CHECK(bad.shared[1][0] == encode(1) && bad.parts[1].vm->actions == 1);
  CHECK(bad.begin(48, nullptr) && bad.run() && bad.parts[1].vm->actions == 2);
}
static void vocal() {
  Rack r;
  build(r, read("examples/vocal.rack"));
  render(r, {key(60)});
  int hits = 0, offs = 0, peak[2] = {};
  for (int i = 0; i < 220; i++) {
    float wave[48]{};
    if (i == 2 || i == 110)
      wave[30] = i == 2 ? .4f : .88f;
    const float *in[Channels] = {wave};
    CHECK(r.begin(48, in) && r.run());
    auto &list = r.parts[0].vm->outgoing;
    CHECK(!r.parts[0].disabled);
    if (wave[30])
      CHECK(r.output(0, 30) != 0);
    for (unsigned j = 0; j < list.count; j++) {
      auto m = list.get(j);
      if (m.port == 1) {
        CHECK(m.data1 == 36);
        hits += m.attack();
        offs += m.release();
        if (m.attack())
          CHECK(list.origins[j].frame == 30);
      } else {
        CHECK(m.port == 2 && m.data1 == 74);
        auto &value = peak[i >= 110];
        value = std::max(value, int(m.data2));
      }
    }
  }
  CHECK(hits == 2 && offs == 2 && peak[0] > 25 && peak[1] > peak[0]);
  Rack pulse;
  build(pulse, read("examples/pulse.rack"));
  for (int i = 0; i < 200; i++)
    render(pulse);
  CHECK(pulse.parts[2].vm->actions > 50 && !pulse.parts[2].vm->program().outputs);
}
static void diagnostics() {
  Rack r;
  build(r, read("examples/harmony.rack"));
  Debugger debug(r);
  Event on[] = {key(60)};
  for (int kind : {9, 12}) {
    r.reset();
    debug.stops = {{{0, -1, 0}, -1, kind, kind == 9 ? 62. : 1.}};
    CHECK(debug.begin(48, nullptr, on));
    CHECK(debug.drive(-1, -1, true) == Debugger::Watchpoint);
    CHECK(debug.drive(-1, -1, true) == Debugger::Boundary);
    auto &list = r.parts[0].vm->outgoing;
    auto src = list.origins[1];
    CHECK(src.input == 0 && src.step > 0 && src.pc >= 0);
    r.reset();
    CHECK(debug.begin(48, nullptr, on));
    CHECK(debug.drive(src.step, -1, false) == Debugger::Count);
    CHECK(r.current == 0 && r.parts[0].vm->trace().pc == src.pc && list.count == 1);
  }
  Rack sink;
  build(sink, "@part Sink - mute\n.io 0 0\nblock:\naction 7\nret\n");
  int calls = 0;
  auto &vm = *sink.parts[0].vm;
  vm.actionContext = &calls;
  vm.onAction = [](void *p, uint32_t id) {
    CHECK(id == 7);
    ++*static_cast<int *>(p);
  };
  Recording take(sink);
  CHECK(take.capture(48, nullptr) && calls == 1);
  CHECK(take.seek(0) && take.seek(0, 0));
  take.debug.drive(1, -1, false);
  CHECK(calls == 1 && vm.actions == 1);
  CHECK(take.seek(0, 0));
  take.audition(true);
  take.debug.drive(1, -1, false);
  CHECK(calls == 2);
  Rack full;
  build(full, R"(@part Overflow - mute
.in midi keys
.out midi lights
.capacity 1
.group m auto midi
block:
  make m,cc,1
  lit m.cc,74
  lit m.value,80
  emit lights,m
  make m,note_off,1
  emit lights,m
  ret
)");
  Debugger test(full);
  test.stops = {{{0, -1, 74}, -1, 10, 75}, {{0, -1, 0}, -1, 11, 0}};
  CHECK(test.begin(48, nullptr, on));
  CHECK(test.drive(-1, -1, true) == Debugger::Watchpoint);
  CHECK(test.drive(-1, -1, true) == Debugger::Watchpoint);
  CHECK(test.drive(-1, -1, true) == Debugger::Boundary);
  CHECK(full.parts[0].vm->outgoing.dropped == 1);
}
static void split() {
  Rack r;
  build(r, read("examples/split.rack"));
  auto &out = render(r, {key(50), key(62), key(47), key(66)});
  CHECK(out.get(0).voice == 1 && out.get(1).voice == 4 && out.get(2).voice == 2 &&
        out.get(3).voice == 5);
  CHECK(r.instruments[0].voices[3].key == 62);
  render(r, {key(62, false), key(50, false)});
  CHECK(r.instruments[0].voices[3].mode == Voice::Tail);
  Rack h;
  build(h, read("examples/highest.rack"));
  expect(render(h, {key(60), key(64), key(67)}), {67});
  CHECK(h.shared[2][0] == encode(60. / 127));
  expect(render(h, {key(60, false), key(64, false)}), {});
  CHECK(h.shared[2][0] == encode(20. / 127));
  expect(render(h, {key(67, false)}), {-67});
  expect(render(h, {key(60), key(64)}), {64});
  expect(render(h, {key(67)}), {67});
}
static void events() {
  Rack r;
  build(r, R"(@part Test - mute
.in midi keys
.in midi controls
.out midi first
.out midi second
.group m auto midi
.index selected auto 1
.index last auto 1
.table velocity b0 0 0.25 0.5 1
block:
  sel i0,velocity
  each m, *
    jeq m.port,controls,switch
    mmatch x,m,2
    jz x,off
    lit last,selected
    shr m.velocity,5
    lkp_arr i0,m.velocity
    to7 m.velocity,out
    emit last,m
    jmp skip
off:
    emit last,m
    jmp skip
switch:
    lit selected,m.value
skip:
  end
  ret
)");
  auto &out = render(r, {key(60)});
  CHECK(out.get(0).port == 1 && out.get(0).data2 == 127);
  render(r, {{0, Event::CC, 2, 1, 1, 2}, key(60, false), key(60)});
  CHECK(out.get(0).port == 1 && out.get(1).port == 2);
  render(r, {key(60, false), key(60), {0, Event::CC, 2, 1, 1, 1}});
  CHECK(out.get(0).port == 2 && out.get(1).port == 2);
  CHECK(!assemble(".in midi a\n.out midi b\n.group m auto midi\nblock:\nemit a,m\nret"));
  CHECK(!assemble(".in midi a\n.out midi b\n.group m auto midi\nblock:\neach m,b\nend\nret"));
}
static void transport() {
  Rack r;
  build(r, read("examples/clock.rack"));
  render(r, {{0, Event::Raw, 1, 0, 0, 0, 250}, {0, Event::Raw, 1, 0, 0, 0, 248}, key(60)});
  for (int j = 0; j < 19; j++)
    render(r);
  render(r, {{0, Event::Raw, 1, 0, 0, 0, 248}});
  auto &vm = *r.parts[0].vm;
  auto step = vm.state().r[19];
  CHECK(step == Word(std::numeric_limits<Phase>::max() / 24 / 960));
  auto phase = vm.state().r[18];
  for (int j = 0; j < 4; j++)
    render(r, {{0, Event::Raw, 1, 0, 0, 0, 252}});
  CHECK(step == vm.state().r[19] && phase != vm.state().r[18]);
  CHECK(vm.incoming.get(0).length == 1 && vm.incoming.get(0).status == 252);
}
static void windows() {
  // A peak barely above threshold crosses in both directions inside one tick.
  for (bool stretch : {false, true}) {
    Rack r;
    build(r, read("examples/vocal.rack"));
    render(r, {key(60), {0, Event::CC, 2, 1, 72, stretch ? 127 : 0}});
    float wave[48]{};
    wave[2] = .12f;
    const float *in[Channels] = {wave};
    CHECK(r.begin(48, in) && r.run());
    auto &list = r.parts[0].vm->outgoing;
    CHECK(list.get(0).attack() && list.get(0).data1 == 36);
    CHECK((list.get(1).port == 1 && list.get(1).release()) == !stretch);
    int later = 0;
    for (int i = 0; i < 34; i++) {
      render(r);
      for (unsigned j = 0; j < list.count; j++)
        later += list.get(j).release();
    }
    CHECK(later == int(stretch));
  }
  Rack empty;
  build(empty, R"(@part Writer - mute
.io 0 0
.shared counter b0 1
setup:
  sel i0,counter
  ret
block:
  lkp_arr i0,0
  add out,0.125
  store i0,0
  ret
)");
  for (int n = 1; n < 5; n++) {
    render(empty);
    auto &vm = *empty.parts[0].vm;
    CHECK(empty.shared[0][0] == encode(n * .125));
    CHECK(!vm.incoming.capacity() && !vm.outgoing.capacity() && !vm.buffer(Output).size);
  }
  Rack strum;
  build(strum, read("examples/strum.rack"));
  expect(render(strum, {key(60), key(64), key(67)}), {});
  Event beat{0, Event::On, 2, 1, 60, 106};
  expect(render(strum, {beat}), {60, 64, 67});
  expect(render(strum, {key(64, false), key(63)}), {});
  expect(render(strum, {{0, Event::Off, 2, 1, 60}}), {-60, -64, -67});
  expect(render(strum, {beat}), {60, 63, 67});
}

static void bursts() {
  for (int capacity : {24, 47, 48, 64}) {
    Rack r;
    build(r, "@part Trio - mute\n.capacity " + std::to_string(capacity) + R"(
.in midi a
.out midi b
.group m auto midi
block:
  each m,a,notes
    iadd m.key,2
    emit b,m
    iadd m.key,4
    emit b,m
    iadd m.key,3
    emit b,m
  end
  ret
)");
    for (bool down : {true, false}) {
      std::vector<Event> notes;
      for (int k = 0; k < 16; k++)
        notes.push_back(key(42 + k, down, 2 * k));
      CHECK(r.begin(48, nullptr, notes) && r.run());
      auto &vm = *r.parts[0].vm;
      CHECK(vm.outgoing.count == unsigned(std::min(capacity, 48)));
      CHECK(vm.outgoing.dropped == 48 - vm.outgoing.count);
      for (unsigned j = 0; j < vm.outgoing.count; j++) {
        const auto m = vm.outgoing.get(j);
        constexpr int interval[] = {2, 6, 9};
        CHECK(m.attack() == down && m.data1 == 42 + j / 3 + interval[j % 3]);
        CHECK(m.time == 2 * (j / 3));
      }
    }
  }
  // An incoming message can be observed independently, or a cell intentionally shared.
  for (bool first : {true, false}) {
    Rack r;
    std::string transpose = R"(@part Up - mute
.in midi keys
.out midi notes
.group m auto midi
.shared flag b0 1
block:
  sel i0,flag
  each m,keys
    iadd m.key,12
    emit notes,m
    mov out,0.5
    store i0,0
  end
  ret
)";
    std::string copy = R"(@part Record - mute
.in midi keys
.out midi notes
.group m auto midi
.shared flag b0 1
.state seen auto 0
block:
  sel i0,flag
  lkp_arr i0,0
  mov seen,out
  each m,keys
    emit notes,m
  end
  ret
)";
    build(r, first ? transpose + copy : copy + transpose);
    render(r, {key(60), key(60)});
    auto &original = *r.parts[int(first)].vm;
    auto &up = *r.parts[int(!first)].vm;
    expect(original.outgoing, {60, 60});
    CHECK(original.outgoing.origins[0].step != original.outgoing.origins[1].step);
    expect(up.outgoing, {72, 72});
    CHECK(original.value(9) == (first ? .5 : 0));
  }
}

// Cross-check an independent native render against every recorded WASM occurrence.
static void traceScore() {
  Rack r;
  build(r, read("examples/harmony.rack"));
  auto block = [&](std::initializer_list<Event> events) {
    auto &out = render(r, events, 128);
    std::cout << out.count;
    for (unsigned i = 0; i < out.count; i++) {
      auto m = out.get(i);
      auto &o = out.origins[i];
      std::cout << " " << int(m.status) << " " << int(m.data1) << " " << int(m.data2) << " "
                << o.step << " " << o.pc;
    }
    for (int j = 0; j < 128; j++)
      std::cout << " " << std::bit_cast<uint32_t>(r.output(0, j));
    std::cout << "\n";
  };
  block({key(60)});
  block({});
  block({key(67)});
  block({{0, Event::CC, 1, 1, 1, 127}});
  block({key(60, false)});
  block({key(67, false)});
  block({key(60), key(60, false), key(60)});
}
int main(int argc, char **argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--trace") {
    traceScore();
    return 0;
  }
  windows();
  bursts();
  transport();
  diagnostics();
  split();
  events();
  harmony();
  records();
  isolation();
  vocal();
  std::cout << "MIDI inputs, batches, Harmony, Vocal Bass, Pulse and fault isolation passed\n";
}
