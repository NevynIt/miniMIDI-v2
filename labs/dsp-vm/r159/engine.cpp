#include "engine.hpp"
// One private Fixed16 translation unit. No build flags spill into the player.
#define DSP_CORE_ONLY 1
#define DSP_FIXED 1
#define DSP_PRECISION 16
#define DSP_PHASE_BITS 32
#define DSP_FM_WEIGHT_BITS 15
#define DSP_FM_ROUND 1
#define DSP_NATIVE_CHAIN 0
#define dsp mm159_fixed
#include "../src/native.cpp"
#undef dsp

namespace mm159 {
const char *reason(Status s) {
  switch (s) {
  case Status::ok:
    return "OK";
  case Status::invalid:
    return "Invalid slot, control, or voice limits";
  case Status::unavailable:
    return "Unknown program, kernel or version";
  case Status::malformed:
    return "Invalid VM hook or record";
  case Status::memory:
    return "Disable another instrument to free memory";
  case Status::draining:
    return "Release held notes or wait for tails to finish";
  case Status::voices:
    return "Voice guarantee or active count exceeds the limit";
  case Status::disabled:
    return "Instrument disabled";
  case Status::busy:
    return "No eligible voice or press queue full";
  case Status::time:
    return "Event is not at the current audio frame";
  case Status::unsupported:
    return "Unsupported message or VM instruction";
  }
  return "Invalid result";
}
namespace {
constexpr Unit programs[] = {
#include "units.inc"
};
constexpr Unit kernel(uint8_t kind) {
  Unit u{};
  u.kind = kind;
  return u;
}
constexpr Patch presets[] = {
    {1, 46, 64, {64, 64}, kernel(FM2), {}},
    {1, 46, 64, {64, 64}, programs[0], {}},
    {1, 82, 64, {64, 64}, kernel(FM5), {}},
    {1, 91, 84, {93, 17}, programs[0], {kernel(Drive), programs[2]}},
    {1, 64, 42, {13, 89}, kernel(FM1), {programs[2], kernel(Drive)}},
    {1, 80, 64, {98, 64}, kernel(Drum), {kernel(Pole), {}}},
    {1, 46, 64, {64, 64}, programs[1], {}},
};
constexpr const char *names[] = {"Tines", "Script", "Brass", "Cascade", "Velvet", "Kit", "Hybrid"};
static_assert(std::size(names) == unsigned(Sound::Count) && std::size(names) == std::size(presets));
} // namespace
const Patch *stock(Sound s) {
  return unsigned(s) < std::size(presets) ? &presets[unsigned(s)] : nullptr;
}
const char *name(Sound s) { return stock(s) ? names[unsigned(s)] : "Unknown"; }

namespace detail {
using namespace mm159_fixed;
using Op = mm159_fixed::Op;
#include "pitch.inc"
static constexpr uint32_t waves[] = {
#include "fm.inc"
};
static_assert(std::size(waves) == 256);
static Status check(const Unit &u, bool effect) {
  if (u.kind != VM) {
    if (u.count)
      return Status::malformed;
    bool valid = effect ? (u.kind == Bypass || u.kind == Drive || u.kind == Pole)
                        : (u.kind == FM1 || u.kind == FM5 || u.kind == FM32 || u.kind == FM2 ||
                           u.kind == Drum);
    return valid ? Status::ok : Status::unavailable;
  }
  if (u.count < 2 || u.count > std::size(u.code))
    return Status::malformed;
  auto reg = [](int x) { return x < 21 || (x >= X && x <= Out); };
  auto arg = [&](int x) { return reg(x) || (x >= Constants && x < Constants + 4); };
  for (unsigned j = 0; j < u.count; ++j) {
    auto i = u.code[j];
    int a = i.a, b = i.b, c = i.c;
    bool ok = false;
    Op op = Op(i.id);
    if ((op == Op::ret) != (j + 1 == u.count) || (op == Op::write) != (j + 2 == u.count))
      return Status::malformed;
    switch (op) {
    case Op::mov:
    case Op::lit:
    case Op::add:
    case Op::sub:
    case Op::mul:
    case Op::iadd:
    case Op::isub:
    case Op::shl:
    case Op::shr:
    case Op::band:
    case Op::adv:
      ok = reg(a) && arg(b);
      break;
    case Op::abs:
    case Op::clip:
      ok = reg(a);
      break;
    case Op::sample:
    case Op::noise:
      ok = reg(a) && reg(b);
      break;
    case Op::next:
      ok = reg(a) && reg(b) && arg(c);
      break;
    case Op::lookup:
      ok = a < 2 && arg(b);
      break;
    case Op::read:
      ok = effect && reg(a) && b == 0;
      break;
    case Op::write:
      ok = a == 0 && arg(b);
      break;
    case Op::native: {
      auto k = native(a);
      ok = k && reg(b) && (k->group ? c + k->bank->fields.size() <= 21 : arg(c));
      break;
    }
    case Op::ret:
      ok = true;
      break;
    default:
      return Status::unsupported;
    }
    if (!ok)
      return Status::malformed;
  }
  return Status::ok;
}
// Same sample-hook ABI as VM::execute. Phase-indexed lookup selects one
// half of the packed FM table. No indirect writes, jumps, or unbounded loops.
static Sample run(State &state, const Unit &u, Sample input) {
  std::array<Word, Out + 1> r;
  std::copy_n(state.r, 21, r.data());
  r[X] = r[Y] = r[Out] = 0;
  auto word = [&](int i) -> Word {
    if (i < Constants)
      return r[i];
    auto p = u.literal[i - Constants];
    return Word(p[0]) | (Word(p[1]) << 8) | (Word(p[2]) << 16) | (Word(p[3]) << 24);
  };
  auto val = [&](int i) { return fromWord(word(i)); };
  auto put = [&](int i, Sample v) { r[i] = toWord(v); };
  for (unsigned pc = 0; pc < u.count; ++pc) {
    auto i = u.code[pc];
    int a = i.a, b = i.b, c = i.c;
    switch (Op(i.id)) {
#include "dispatch.inc"
    case Op::lookup:
      put(Out, fromWord(waves[word(b) >> 24] >> (16 * a)));
      break;
    case Op::native: {
      auto k = native(a);
      put(b, k->group ? k->group(val(b), r.data() + c) : k->run(val(b), val(c)));
      break;
    }
    case Op::read:
      put(a, input);
      break;
    case Op::write:
      std::copy_n(r.data(), 21, state.r);
      return val(b); // validator requires final RET
    default:
      return 0;
    }
  }
  return 0;
}
void attack(State &s, const Unit &u, unsigned key) {
  s = {};
  auto r = s.r;
  constexpr int ratios[] = {1, 2, 1, 3, 2, 5};
  for (int i = 0; i < 6; i++) {
    r[3 * i + 1] = usbPitch[key] * ratios[i];
    r[3 * i + 2] = (i & 1) ? 5200 : 6600;
  }
  r[18] = 3100;
  if (u.kind == Drum) {
    r[1] = usbPitch[key == 35 || key == 36 ? 34 : 50];
    r[4] = r[1] * 3;
    r[6] = 0xa1234567u + key;
    r[7] = key == 35 || key == 36 ? 0 : (key == 42 || key == 46 ? 2 : 1);
  }
}
Sample synth(State &s, const Unit &u, unsigned colour) {
  auto r = s.r;
  r[5] = colour * 133;
  if (u.kind == VM)
    return run(s, u, 0);
  if (u.kind != Drum)
    return native(u.kind)->group(0, r);
  // Short FM pitch dive for the kick, seeded noise for snare and hats.
  auto z = r[6];
  z ^= z << 13;
  z ^= z >> 17;
  z ^= z << 5;
  r[6] = z;
  auto noise = scale(fromWord(z), 7000);
  if (r[7] == 2)
    return noise;
  r[1] -= r[1] >> 12;
  auto tone = native(FM2)->group(0, r);
  return r[7] ? add(noise, scale(tone, 16000)) : tone;
}
Sample process(State &s, const Unit &u, Sample in, unsigned knob) {
  if (u.kind == Bypass)
    return in;
  s.r[1] = toWord(midiLevel(knob));
  if (u.kind == VM)
    return run(s, u, in);
  if (u.kind == Pole)
    return native(Pole)->group(in, s.r);
  return native(Drive)->run(in, fromWord(s.r[1]));
}
} // namespace detail
Status validate(const Patch &p) {
  if (p.version != 1)
    return Status::unavailable;
  if (p.colour > 127 || p.pan > 127 || p.amount[0] > 127 || p.amount[1] > 127)
    return Status::invalid;
  auto status = detail::check(p.voice, false);
  for (auto &fx : p.insert)
    if (status == Status::ok)
      status = detail::check(fx, true);
  return status;
}
Status Insert::load(const Unit &u) {
  auto result = detail::check(u, true);
  if (result == Status::ok) {
    code = u;
    reset();
  }
  return result;
}
} // namespace mm159
