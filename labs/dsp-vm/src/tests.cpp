#include "dsp/vm.hpp"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <set>
using namespace dsp;
#define CHECK(e)                                                                                   \
  do {                                                                                             \
    if (!(e)) {                                                                                    \
      std::cerr << "Failed line " << __LINE__ << " " << #e << "\n";                                \
      std::exit(1);                                                                                \
    }                                                                                              \
  } while (false)
std::set<Op> executed;
static Program compile(std::string text) {
  auto a = assemble(text);
  if (!a)
    std::cerr << a.error << "\n";
  CHECK(a);
  auto bytes = save(a.program);
  auto decoded = load(bytes.data(), bytes.size());
  CHECK(decoded);
  CHECK(save(decoded.program) == bytes);
  auto source = disassemble(decoded.program);
  auto roundtrip = assemble(source);
  CHECK(roundtrip && source == disassemble(roundtrip.program));
  return std::move(decoded.program);
}
static std::string example(std::string name) {
  std::ifstream f("examples/" + name + ".dsp");
  CHECK(f);
  return {std::istreambuf_iterator<char>(f), {}};
}
static void trace(VM &vm) {
  while (vm.running()) {
    executed.insert(vm.program().code.at(vm.trace().pc).op);
    vm.step();
  }
  CHECK(vm.trace().fault == Fault::None);
}
static void near(double a, double b, double tolerance = 0.0001) {
  if (std::abs(a - b) > tolerance)
    std::cerr << a << " != " << b << "\n";
  CHECK(std::abs(a - b) <= tolerance);
}
static void exercise() {
  auto precision = compile("sample:\n mov x,0.123456789\n write 0,x\n ret");
  CHECK(assemble(disassemble(precision)).program.literals == precision.literals);
  VM phase(compile("sample:\n sample x,r0\n sample y,r0\n adv r0,12\n ret"));
  phase.begin(1);
  trace(phase);
  CHECK(phase.state().r[X] == phase.state().r[Y] && phase.state().r[0] == 12);
  VM life(compile(R"(
.param a r10 0 1 0.002 s -
.param d r11 0 1 0.1 s -
.param s r12 0 1 0.6 ratio -
.param tail r13 0 1 0.2 s -
block:
  slot r0
  note r1, 0.543307
  adsr r2, 1, a
  mulcarry r2, 0.8, r7
  done
  ret
)"));
  life.begin(4);
  trace(life);
  CHECK(life.state().r[1] == increment(440, 48000));
  VM math(compile(R"(
.io 1 1
.alias tmp r0
setup:
 lit tmp, 20
 imul tmp, 2
 isub tmp, 10
 iadd tmp, 4
 shr tmp, 1
 band tmp, 15
 jnz tmp, ok
 ret
ok:
 dec tmp
 jz tmp, zero
 ret
zero:
 jmp here
here:
 size r1
 ret
block:
 clear out0
 mix out0, in0
 gain out0, 0.5
 ret
sample:
 frame r2
 mov x, -0.75
 abs x
 add x, 0.5
 clip x
 sub x, 0.5
 scale x, 0.5
 sel i1, r3
 mov out, x
 store i1, 1
 noise y, r5
 ret
)"));
  math.begin(19);
  std::fill_n(math.buffer(Input).data, 19, encode(.25));
  trace(math);
  CHECK(math.value(0) == 0 && math.state().r[1] == 19 && math.state().r[2] == 18 &&
        math.state().r[5]);
  near(math.value(4), .25);
  near(decode(math.buffer(Output).data[10]), .125);
  VM wav(compile(R"(
.table wave b0 0 0.5 -1 0
.index phase r0 0
.param cutoff r2 100 10000 800 hz 74
block:
 coeff r12, cutoff, 0.7
 sel i0, wave
 ret
sample:
 lookup i0, phase
 mov x, out
 filter x, r6, r12
 write 0, x
 ret
)"));
  wav.begin(32);
  trace(wav);
  for (auto n :
       {"duobell", "pluck", "lowpass", "drive", "sidechain", "glass", "ring", "echo", "click", "twins"}) {
    VM v(compile(example(n)));
    for (auto hook : {Hook::Attack, Hook::Release, Hook::Stop}) {
      v.begin(32, hook);
      trace(v);
    }
  }
  VM messages(compile(R"(
.in midi keys
.out midi synth
.group m auto midi
block:
  mcount r10
  mread r11, 0
  mload m, 0
  mmatch r12, m, 2
  from7 r13, m.velocity
  to7 r14, r13
  make m, note_on, 1
  lit m.key, C4
  to7 m.velocity, 0.5
  emit synth, m
  mpeek r15, 1
  mpoke 1, r15
  mroom r16
  mfailed r17
  ult r18, 1, 2
  idiv r10, 1
  action r10
  ret
)"));
  messages.incoming.append({144, 60, 101, 3, 1});
  messages.begin(48);
  trace(messages);
  CHECK(messages.state().r[14] == 101 && messages.outgoing.get(0).data2 == 64);
  CHECK(messages.state().r[11] == 0x3c90 && messages.actions == 1);
  // All MIDI notes must agree with the reference, including table and
  // non-table rates, live dispatch, and one-instruction debugging.
  auto pitch = compile("block:\n from7 r1,r0\n note r2,r1\n inc r0\n ret");
  for (unsigned rate : {44100, 48000, 96000}) {
    VM live(pitch, rate), stepped(pitch, rate);
    for (int key = 0; key < 128; ++key) {
      live.begin(48);
      CHECK(live.run());
      stepped.begin(48);
      trace(stepped);
      CHECK(live.state().r == stepped.state().r);
      CHECK(live.state().r[1] == toWord(encode(key / 127.)));
      CHECK(live.state().r[2] == increment(440 * std::exp2((key - 69) / 12.), rate));
      CHECK(live.trace().cost == stepped.trace().cost && live.trace().steps == 4);
    }
  }
  for (int i = 0; i < int(Op::Count); i++)
    if (!executed.contains(Op(i)))
      std::cerr << "Missing " << specs[i].name << "\n";
  CHECK(executed.size() == size_t(Op::Count));
}
static void limits() {
  for (auto text :
       {".param gain r5 0 1 1 ratio 74\nblock:\nmov gain, 0",
        ".param gain r5 0 1 1 ratio 74\nblock:\ncoeff r2,gain,0.5", "", "block:\n jmp missing",
        "block:\n mov r90, 1", "block:\n adv x, -1", "sample:\n mov x, nan", "sample:\n mov x, 1.5",
        "sample:\n write 1, x", "block:\n native unknown, x, y", "block:\n coeff r62,r0,1",
        "block:\n clear in0", ".buffer a b0 65537\nblock:\n ret", ".state x auto 1\nblock:\nret",
        ".reserve abc auto 65\nblock:\nret", "block:\nblock:\nret", "block:\n nonsense"})
    CHECK(!assemble(text));
  for (auto [code, f] : std::initializer_list<std::pair<std::string, Fault>>{
           {example("runaway"), Fault::Limit},
           {"block:\ncall block", Fault::Stack},
           {"block:\n inc x", Fault::PC},
           {"block:\nstore i1,0", Fault::Address},
           {".table tab b0 0\nblock:\nsel i0,tab\nstore i0,0", Fault::Address},
           {".buffer a b0 4\nblock:\nsel i1,a\nlkp_arr i1,4", Fault::Address},
           {"block:\nwrap r0,0", Fault::Numeric}}) {
    VM v(compile(code));
    float in[4] = {.25}, out[4];
    const float *inputs[] = {in};
    float *outputs[] = {out};
    CHECK(!v.process(inputs, outputs, 4));
    CHECK(v.trace().fault == f);
    near(out[0], v.program().inputs ? .25 : 0);
    CHECK(!v.process(nullptr, nullptr, Frames + 1));
  }
  auto bytes = save(compile(example("glass")));
  for (size_t n = 0; n < bytes.size(); n++)
    CHECK(!load(bytes.data(), n));
  std::mt19937 rand(32);
  for (int j = 0; j < 2000; j++) {
    auto x = bytes;
    x[rand() % (x.size() - 4)] ^= 1u << (rand() % 8);
    CHECK(!load(x.data(), x.size()));
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < x.size() - 4; i++)
      hash = (hash ^ x[i]) * 16777619u;
    for (int k = 0; k < 4; k++)
      x[x.size() - 4 + k] = uint8_t(hash >> (8 * k));
    auto a = load(x.data(), x.size());
    if (a) {
      VM v(std::move(a.program));
      v.process(nullptr, nullptr, 8, Hook::Attack);
    }
  }
}
static void playback() {
  auto p = compile(example("echo"));
  VM original(p);
  CHECK(original.midi(74, 64) && !original.midi(200, 20));
  near(original.value(12), 64. / 127);
  float in[256] = {.5}, a[256], b[256];
  const float *inputs[] = {in};
  float *outputs[] = {a, b};
  CHECK(original.process(inputs, outputs, 128));
  near(a[0], .5);
  in[0] = 0;
  for (int i = 1; i < 75; i++)
    CHECK(original.process(inputs, outputs, 128));
  auto saved = original.snapshot();
  VM edited(p);
  edited.preserve(original);
  CHECK(edited.process(inputs, outputs, 128));
  near(a[0], .3);
  near(a[1], 0);
  near(b[0], .3);
  VM replay(p);
  CHECK(replay.restore(saved));
  CHECK(!replay.restore({}));
  replay.begin(128);
  CHECK(replay.run(p.entry("sample")));
  CHECK(replay.running());
  trace(replay);
  CHECK(replay.snapshot() == edited.snapshot());
  for (int i = 0; i < 128; i++)
    near(float(decode(replay.buffer(Output).data[i])), a[i], 0);
  VM reset(p);
  reset.process(inputs, outputs, 128);
  near(a[0], 0);
  VM voices(compile(example("twins")));
  CHECK(voices.process(nullptr, outputs, 128));
  CHECK(voices.state().r[0] != voices.state().r[2] && a[100] != b[100]);
  auto synth = compile(example("pluck"));
  VM first(synth), second(synth);
  CHECK(first.control(12, 440) && !first.control(9, 1));
  CHECK(second.control(12, 440));
  CHECK(first.process(nullptr, outputs, 256, Hook::Attack));
  float other[256];
  float *oo[] = {other, nullptr};
  for (int i = 0; i < 256; i += 16) {
    oo[0] = other + i;
    CHECK(second.process(nullptr, oo, 16, i ? Hook::Count : Hook::Attack));
  }
  CHECK(!std::memcmp(other, a, sizeof(a)));
  for (int block = 0; block < 380; block++)
    CHECK(first.process(nullptr, outputs, 128));
  for (int i = 0; i < 128; i++)
    CHECK(std::abs(a[i]) < 0.00015f);
  CHECK(first.process(nullptr, outputs, 128, Hook::Stop));
  near(a[10], 0);
  auto phase = increment(440, 48000);
  near(phase * 48000.0 / cycle, 440, 24000 / cycle + 1e-7);
  VM low(compile(example("lowpass")));
  const float *ii[] = {in, in};
  double early = 0, late = 0;
  for (int k = 0; k < 100; k++) {
    for (int j = 0; j < 128; j++)
      in[j] = .5 * std::sin((k * 128 + j) * 6.28318530718 * (k < 50 ? 100 : 10000) / 48000);
    CHECK(low.process(ii, outputs, 128));
    for (float v : std::span(a, 128)) {
      CHECK(std::isfinite(v));
      if (k == 49)
        early += v * v;
      if (k == 99)
        late += v * v;
    }
  }
  CHECK(early > 5 && late < early * .01);
}
int main() {
  exercise();
  limits();
  playback();
  std::cout << executed.size() << " opcodes executed, profile " << int(profile) << " passed\n";
}
