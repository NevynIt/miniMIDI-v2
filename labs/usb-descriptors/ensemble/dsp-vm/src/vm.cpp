#include "dsp/vm.hpp"
#include <cstring>

namespace dsp {
const char *reason(Fault e) {
  switch (e) {
  case Fault::None:
    return "";
  case Fault::Limit:
    return "Execution budget exhausted";
  case Fault::Address:
    return "Buffer bounds or write protection";
  case Fault::Stack:
    return "Call stack full";
  case Fault::PC:
    return "Fell off the end of code";
  case Fault::Numeric:
    return "Non-finite signal or invalid arithmetic";
  default:
    return "Invalid block layout";
  }
}
VM::VM(Program program, unsigned rate)
    : VM(std::make_shared<const Program>(std::move(program)), rate) {}
VM::VM(std::shared_ptr<const Program> program, unsigned rate, bool linked)
    : owner(std::move(program)), p(*owner), hz(std::clamp(rate, 8000u, 384000u)) {
  if (!validate(p).empty()) {
    fail(Fault::Layout);
    return;
  }
  const char *names[] = {"setup", "attack", "release", "stop", "block", "sample"};
  for (int i = 0; i < int(Hook::Count); i++)
    hooks[i] = p.entry(names[i]);
  if (p.midiInputs())
    incoming.reserve(p.capacity);
  if (p.midiOutputs())
    outgoing.reserve(p.capacity);
  valid = true;
  post = p.entry("postblock");
  reset();
  for (int i = 0; i < Buffers; i++) {
    if (linked && p.buffers[i].storage != Buffer::Private)
      continue;
    mem[i] = p.buffers[i].table;
    mem[i].resize(p.buffers[i].size);
  }
  for (int i = 0; i < p.inputs; i++)
    mem[Input + i].resize(Frames);
  for (int i = 0; i < p.outputs; i++)
    mem[Output + i].resize(Frames);
  for (auto i : p.code)
    if (i.op == Op::native) {
      if (i.a >= kernels.size()) { fail(Fault::Layout); valid = false; return; }
      kernels[i.a] = native(i.a);
    }
#if DSP_FIXED && DSP_NATIVE_CHAIN
  resolveChain();
#endif
}
#if DSP_FIXED && DSP_NATIVE_CHAIN
void VM::resolveChain() {
  int pc = hooks[int(Hook::Sample)];
  if (pc < 0)
    return;
  unsigned n = 0, cost = 2; // WRITE and RET
  while (size_t(pc + 1) < p.code.size()) {
    auto ins = p.code[pc++];
    if (ins.op == Op::write && ins.b == X && n && p.code[pc].op == Op::ret) {
      chain.count = n;
      chain.cost = cost;
      chain.output = mem[Output + ins.a].data();
      return;
    }
    if (ins.op != Op::native || ins.b != X || n == std::size(chain.calls))
      return;
    auto *kernel = kernels[ins.a];
    if (!kernel->group)
      return;
    chain.calls[n++] = {kernel->group, s.r.data() + ins.c};
    cost += 1 + kernel->cost;
  }
}
#endif
void VM::reset() {
  s = {};
  incoming.clear();
  outgoing.clear();
  actions = 0;
  finished = false;
  t = {};
  if (cached) s = initial;
  else for (int i = 0; i < RegCount; i++) {
    auto &r = p.regs[i];
    if (r.kind == "param")
      control(i, r.initial);
#if DSP_FIXED
    else if (r.initial == 0)
      continue; // Already zeroed with State. Avoid soft-float conversion on reset.
#endif
    else if (r.kind == "index")
      s.r[i] = Word(r.initial);
    else
      s.r[i] = toWord(encode(r.initial));
  }
  s.indirect.fill(255);
  if (!cached) { initial = s; cached = true; }

  for (int i = 0; i < Buffers; i++)
    if (p.buffers[i].table.empty() && p.buffers[i].storage == Buffer::Private)
      std::fill(mem[i].begin(), mem[i].end(), Sample{});
}
View VM::buffer(int i) {
  if (i < 0 || i >= int(mem.size()))
    return {};
  if (i < Buffers && p.buffers[i].storage != Buffer::Private) {
    auto &b = p.buffers[i];
    return {external[i] ? external[i] : mem[i].data(),
            b.storage == Buffer::Stream ? unsigned(frames) : b.size, true};
  }
  auto &m = mem[i];
  return {m.data(), unsigned(i < Buffers ? m.size() : std::min(size_t(frames), m.size())),
          i >= Output || (i < Buffers && p.buffers[i].table.empty())};
}
void VM::preserve(const VM &old) {
  if (!valid || !old.valid || hz != old.hz)
    return;
  for (int i = 0; i < RegCount; i++) {
    auto &r = p.regs[i];
    if (r.name.empty() || r.kind == "meter")
      continue;
    for (int j = 0; j < RegCount; j++) {
      auto &prev = old.p.regs[j];
      if (r.name == prev.name && r.kind == prev.kind && r.low == prev.low && r.high == prev.high &&
          r.unit == prev.unit) {
        s.r[i] = old.s.r[j];
        refresh(i);
      }
    }
  }
  for (int i = 0; i < Buffers; i++) {
    auto &b = p.buffers[i];
    if (!b.size || !b.table.empty())
      continue;
    for (int j = 0; j < Buffers; j++) {
      auto &prev = old.p.buffers[j];
      if (b.name == prev.name && b.size == prev.size && prev.table.empty())
        std::copy(old.mem[j].begin(), old.mem[j].end(), mem[i].begin());
    }
  }
}
bool VM::control(int reg, double v) {
  if (reg < 0 || reg >= RegCount || !std::isfinite(v))
    return false;
  auto &r = p.regs[reg];
  if (r.kind != "param")
    return false;
  s.r[reg] = toWord(encode(std::clamp((v - r.low) / (r.high - r.low), 0., 1.)));
  refresh(reg);
  return true;
}
namespace {
[[maybe_unused]] unsigned lossBits(unsigned rate) {
#if DSP_FIXED && DSP_PRECISION == 16
  return unsigned(std::bit_width(rate)) + 8;
#else
  (void)rate;
  return 31;
#endif
}
} // namespace
void VM::refresh(int reg) {
  auto &r = p.regs[reg];
  if (r.kind != "param" || r.unit != "t60" || r.low < .05 || r.high > 60)
    return;
  auto v = value(reg);
  if (!std::isfinite(v) || v < .049 || v > 61) {
    losses[reg] = 0;
    return;
  }
  double exponent = -6.907755278982137 / (v * hz);
#if DSP_FIXED
  losses[reg] = Word(std::round(-std::expm1(exponent) * double(uint32_t(1) << lossBits(hz))));
#else
  losses[reg] = toWord(Sample(std::exp(exponent)));
#endif
}
double VM::factor(int reg) const {
  if (reg < 0 || reg >= RegCount)
    return 0;
#if DSP_FIXED
  return 1 - double(losses[reg]) / double(uint32_t(1) << lossBits(hz));
#else
  return fromWord(losses[reg]);
#endif
}
double VM::mapped(int reg, unsigned position) const {
  if (reg < 0 || reg >= RegCount || position > 127)
    return 0;
  auto &r = p.regs[reg];
  double x = position / 127.;
  if (r.curve == -2)
    return position == 127 ? r.high : r.low * std::pow(r.high / r.low, x);
  if (r.curve >= 0) {
    auto &tab = p.buffers[r.curve].table;
    double k = x * (tab.size() - 1);
    auto j = std::min(size_t(k), tab.size() - 2);
    auto fraction = [](Sample a) { return a == encode(1) ? 1. : double(decode(a)); };
    x = fraction(tab[j]) + (k - j) * (fraction(tab[j + 1]) - fraction(tab[j]));
  }
  return r.low + (r.high - r.low) * x;
}
bool VM::midi(unsigned cc, unsigned v) {
  if (cc > 127 || v > 127)
    return false;
  bool ok = false;
  for (int j = 0; j < RegCount; j++)
    if (p.regs[j].cc == int(cc)) {
      control(j, mapped(j, v));
      ok = true;
    }
  return ok;
}
double VM::value(int i) const {
  if (i < 0 || i > Out)
    return 0;
#if DSP_FIXED
  double v = double(fromWord(s.r[i])) / one;
#else
  double v = fromWord(s.r[i]);
#endif
  if (i >= RegCount)
    return v;
  auto &r = p.regs[i];
  if (r.kind == "index")
    return uint32_t(s.r[i]);
  if (r.kind == "param" && fromWord(s.r[i]) == encode(1))
    return r.high;
  return r.low + v * (r.high - r.low);
}
void VM::prepare(int n) {
  t = {};
  manual = false;
  outgoing.clear();
#ifndef DSP_CORE_ONLY
  lastInput = -1;
  stepBase = 0;
#endif
  if (!valid || n < 1 || n > Frames) {
    fail(Fault::Layout);
    return;
  }
  frames = n;
  for (int i = 0; i < p.outputs; i++)
    std::fill_n(mem[Output + i].data(), n, Sample{});
  for (int i = 0; i < Buffers; i++)
    if (p.buffers[i].storage == Buffer::Stream && !external[i])
      std::fill_n(mem[i].data(), n, Sample{});
}
void VM::invoke(Hook h, int frame) {
  manual = true;
  t.pc = h == Hook::Post ? post : hooks[int(h)];
  t.frame = frame;
  t.hook = h;
  t.depth = 0;
  if (t.pc >= 0)
    s.r[X] = s.r[Y] = s.r[Out] = 0;
}
void VM::begin(int n, Hook e) {
  prepare(n);
  startPrepared(e);
}
void VM::startPrepared(Hook e) {
  if (t.fault != Fault::None)
    return;
  event = e;
  // Start the first available hook. Missing hooks incur no dispatch.
  if (s.fresh && hooks[0] >= 0) {
    t.pc = hooks[0];
    s.r[X] = s.r[Y] = s.r[Out] = 0;
  } else
    schedule();
  s.fresh = false;
}
void VM::schedule() {
  auto start = [&](Hook h) {
    int pc = hooks[int(h)];
    if (pc < 0)
      return false;
    t.pc = pc;
    t.hook = h;
    s.r[X] = s.r[Y] = s.r[Out] = 0;
    return true;
  };
  if (t.hook == Hook::Setup && event >= Hook::Attack && event <= Hook::Stop && start(event))
    return;
  if (t.hook < Hook::Block && start(Hook::Block))
    return;
  if (t.hook == Hook::Sample)
    t.frame++;
  if (t.hook == Hook::Post) {
    t.pc = -1;
    return;
  }
  if (t.frame < frames && start(Hook::Sample))
    return;
  t.pc = post;
  if (post >= 0) {
    t.hook = Hook::Post;
    t.frame = frames - 1;
    s.r[X] = s.r[Y] = s.r[Out] = 0;
  }
}
bool VM::charge(unsigned n) {
  if (n > unsigned(2048 + frames * 512) - t.cost) {
    fail(Fault::Limit);
    return false;
  }
  t.cost += n;
  return true;
}
// RBJ low-pass from miniMIDI dsp/iir.cpp. Normalize coefficients at control rate.
// Fixed kernels store coefficients in Q3.(width-3), histories in Q1.(width-1).
static void coefficients(Word *k, double freq, double q, unsigned rate) {
  double w = 6.283185307179586 * std::clamp(freq / rate, 0.0001, 0.49);
  double cs = std::cos(w), alpha = std::sin(w) / (2 * std::clamp(q, 0.1, 20.));
  double coeffs[] = {(1 - cs) / 2, 1 - cs, (1 - cs) / 2, -2 * cs, 1 - alpha};
  for (int i = 0; i < 5; i++)
    k[i] = toWord(encode(coeffs[i] / (1 + alpha) / (DSP_FIXED ? 4 : 1)));
}
static Sample biquad(Sample x, Word *h, const Word *k) {
  auto at = [&](int i) { return fromWord(k[i]); };
  auto old = [&](int i) { return fromWord(h[i]); };
#if DSP_FIXED
  // Drop two guard bits before accumulation so five products fit the widened type.
  auto prod = [](Sample a, Sample b) { return (Wide(a) * b) >> 2; };
  Wide sum = prod(x, at(0)) + prod(old(0), at(1)) + prod(old(1), at(2)) - prod(old(2), at(3)) -
             prod(old(3), at(4));
  Sample y = saturate((sum + (one >> 5)) >> (Coefficient::frac_bits - 2));
#else
  Sample y = x * at(0) + old(0) * at(1) + old(1) * at(2) - old(2) * at(3) - old(3) * at(4);
#endif
  h[1] = h[0];
  h[0] = toWord(x);
  h[3] = h[2];
  h[2] = toWord(y);
  return y;
}
#if DSP_FIXED
static unsigned midiPosition(Sample v) {
  return (Wide(std::max<Sample>(0, v)) * 127 + one / 2) >> (bits - 1);
}
#if DSP_PRECISION == 16
// The USB engine runs at 48 kHz. Share this table across every voice.
static constexpr auto usbPitch = [] {
  std::array<Phase, 128> table{};
  constexpr double semitone = 1.0594630943592953;
  double step = 440 * cycle / 48000;
  for (int k = 69; k >= 0; --k, step /= semitone)
    table[k] = Phase(step + .5);
  step = 440 * cycle / 48000;
  for (int k = 69; k < 128; ++k, step *= semitone)
    table[k] = Phase(step + .5);
  return table;
}();
#endif
#endif
// Keep the live interpreter in one stack frame until a hook returns.
// The debugger exits at the same instruction boundary after a single step.
bool VM::execute(bool single) {
  if (!running())
    return false;
dispatch:
  if (size_t(t.pc) >= p.code.size()) {
    fail(Fault::PC);
    return false;
  }
  ++t.steps;
  if (!charge(1))
    return false;
  auto ins = p.code[t.pc];
  int a = ins.a, b = ins.b, c = ins.c, next = t.pc + 1;
  auto &r = s.r;
  auto word = [&](int arg) { return arg < Constants ? r[arg] : p.literals[arg - Constants]; };
  auto val = [&](int arg) { return fromWord(word(arg)); };
  auto put = [&](int reg, Sample v) {
    if (!std::isfinite(v))
      fail(Fault::Numeric);
    else
      r[reg] = toWord(v);
  };
  switch (ins.op) {
  case Op::mcount:
    r[a] = incoming.count;
    break;
  case Op::mroom:
    r[a] = outgoing.capacity() - outgoing.count;
    break;
  case Op::mfailed:
    r[a] = outgoing.dropped;
    break;
  case Op::make:
  case Op::mload: {
    Message m;
    if (ins.op == Op::mload) {
      auto idx = word(b);
      if (idx >= incoming.count) {
        fail(Fault::Address);
        break;
      }
      m = incoming.get(idx);
#ifndef DSP_CORE_ONLY
      lastInput = int(idx);
#endif
    } else {
      auto status = word(b), ch = word(c);
      if (status >= 128 && status <= 255 && (status >= 240 || (ch && ch <= 16))) {
        m.status = status < 240 ? (status & 240) | (ch - 1) : status;
        m.length = midiLength(m.status);
      }
    }
    const Word fields[] = {m.status, m.data1,           m.data2, m.length, m.port,
                           m.time,   Word(m.channel()), m.voice, m.status};
    static_assert(std::size(fields) == MidiFields);
    std::copy_n(fields, MidiFields, &r[a]);
    break;
  }
  case Op::mmatch: {
    Message m{uint8_t(r[b]), uint8_t(r[b + 1]), uint8_t(r[b + 2])};
    r[a] = m.matches(word(c));
    break;
  }
  case Op::emit: {
    Word port = word(a), status = r[b], channel = r[b + 6];
    bool invalid = port > 255 || status > 255 || r[b + 1] > 127 || r[b + 2] > 127 || r[b + 3] > 3 ||
                   r[b + 7] > 16;
    // Editing status directly can change the channel. Explicit channel edits win.
    if (status < 240 && status == r[b + 8]) {
      if (!channel || channel > 16)
        invalid = true;
      else
        status = (status & 240) | (channel - 1);
    }
    Message m{uint8_t(status), uint8_t(r[b + 1]), uint8_t(r[b + 2]), uint8_t(r[b + 3]),
              uint8_t(port),   uint8_t(r[b + 5]), uint8_t(r[b + 7]), uint8_t(invalid)};
    if (outgoing.append(m)) {
#ifndef DSP_CORE_ONLY
      outgoing.origins[outgoing.count - 1] = {
          int(stepBase + t.steps - 1), t.pc, t.frame, lastInput, -1, m};
#endif
    }
    break;
  }
  case Op::mread:
  case Op::mpeek: {
    auto &list = ins.op == Op::mread ? incoming : outgoing;
    if (word(b) >= 4 * list.count)
      fail(Fault::Address);
    else
      r[a] = list.word(word(b));
    break;
  }
  case Op::mpoke:
    if (word(a) >= 4 * outgoing.count)
      fail(Fault::Address);
    else {
      outgoing.write(word(a), uint16_t(word(b)));
#ifndef DSP_CORE_ONLY
      outgoing.origins[word(a) / 4].edit = int(stepBase + t.steps - 1);
#endif
    }
    break;
  case Op::ult:
    r[a] = uint32_t(word(b)) < uint32_t(word(c));
    break;
  case Op::to7: {
    auto v = val(b);
#if DSP_FIXED
    r[a] = midiPosition(v);
#else
    if (!std::isfinite(v))
      fail(Fault::Numeric);
    else
      r[a] = Word(std::clamp(v, Sample(0), Sample(1)) * 127 + Sample(0.5));
#endif
    break;
  }
  case Op::from7: {
    auto v = std::min<Word>(127, word(b));
    put(a, midiLevel(v));
    break;
  }
  case Op::action:
    ++actions;
#ifndef DSP_CORE_ONLY
    if (replay)
      break;
#endif
    if (onAction)
      onAction(actionContext, uint32_t(word(a)));
    break;
  case Op::mov:
  case Op::lit:
    r[a] = word(b);
    break;
  case Op::add:
    put(a, add(val(a), val(b)));
    break;
  case Op::sub:
    put(a, sub(val(a), val(b)));
    break;
  case Op::mul:
    put(a, scale(val(a), val(b)));
    break;
  case Op::slot:
    r[a] = slot;
    break;
  case Op::done:
    finished = true;
    break;
  case Op::note: {
#if DSP_FIXED && DSP_PRECISION == 16
    if (hz == 48000) {
      r[a] = usbPitch[midiPosition(val(b))];
      break;
    }
#endif
    double note = decode(val(b));
    if (!std::isfinite(note))
      fail(Fault::Numeric);
    else
      r[a] =
          increment(440 * std::exp2((std::round(std::clamp(note, 0., 1.) * 127) - 69) / 12.), hz);
    break;
  }
  case Op::decay: {
    if (val(a) < 0 || !losses[b]) {
      fail(Fault::Numeric);
      break;
    }
#if DSP_FIXED
    using Product = std::make_unsigned_t<Wide>;
    unsigned bits = lossBits(hz);
    Product mask = (Product(1) << bits) - 1;
    Product product = Product(val(a)) * losses[b] + (r[c] & mask);
    put(a, Sample(val(a) - Sample(product >> bits)));
    r[c] = Word(product & mask);
#else
    put(a, scale(val(a), fromWord(losses[b])));
    r[c] = 0;
#endif
    break;
  }
  case Op::adsr: {
    // Four consecutive words hold level, segment, elapsed samples and start level.
    auto &stage = r[a + 1], &age = r[a + 2], &start = r[a + 3];
    bool gate = val(b) > 0;
    if ((gate && (stage == 0 || stage >= 4)) || (!gate && stage > 0 && stage != 4)) {
      stage = gate ? 1 : 4;
      age = 0;
      start = r[a];
    }
    if (!stage) {
      r[a] = 0;
      break;
    }
    if (stage == 3) {
      put(a, encode(value(c + 2)));
      break;
    }
    double seconds = value(c + (stage == 1 ? 0 : stage == 2 ? 1 : 3));
    if (!std::isfinite(seconds) || seconds < 0 || seconds > 61 || !std::isfinite(value(c + 2))) {
      fail(Fault::Numeric);
      break;
    }
    auto count = std::max(1u, unsigned(seconds * hz + .5));
    Sample end = stage == 1 ? encode(1) : stage == 2 ? encode(value(c + 2)) : 0;
    if (age >= count - 1) {
      put(a, end);
      start = r[a];
      age = 0;
      stage = stage == 1 ? 2 : stage == 2 ? 3 : 0;
    } else {
      ++age;
#if DSP_FIXED
      put(a, Sample(fromWord(start) + (int64_t(end) - fromWord(start)) * int64_t(age) / count));
#else
      put(a, fromWord(start) + (end - fromWord(start)) * Sample(age) / count);
#endif
    }
    break;
  }
  case Op::mulcarry: {
#if DSP_FIXED
    // Feed discarded low bits back into the next multiply. A slowly decaying
    // envelope would otherwise stick once the decrement rounds to zero.
    Wide product = Wide(val(a)) * val(b) + Wide(r[c] & (one - 1));
    put(a, saturate(product >> Level::frac_bits));
    r[c] = Word(product) & (one - 1);
#else
    put(a, scale(val(a), val(b)));
    r[c] = 0;
#endif
    break;
  }
  case Op::abs:
    put(a, val(a) < 0 ? sub(0, val(a)) : val(a));
    break;
  case Op::clip:
    put(a, clip(val(a)));
    break;
  case Op::iadd:
    r[a] = uint32_t(r[a] + word(b));
    break;
  case Op::isub:
    r[a] = uint32_t(r[a] - word(b));
    break;
  case Op::idiv:
    if (!uint32_t(word(b)))
      fail(Fault::Numeric);
    else
      r[a] = uint32_t(r[a]) / uint32_t(word(b));
    break;
  case Op::imul:
    r[a] = uint32_t(r[a] * word(b));
    break;
  case Op::shl:
    r[a] = uint32_t(r[a]) << (word(b) & 31);
    break;
  case Op::shr:
    r[a] = uint32_t(r[a]) >> (word(b) & 31);
    break;
  case Op::band:
    r[a] = uint32_t(r[a] & word(b));
    break;
  case Op::inc:
    r[a] = uint32_t(r[a] + 1);
    break;
  case Op::dec:
    r[a] = uint32_t(r[a] - 1);
    break;
  case Op::wrap:
    if (!uint32_t(word(b)))
      fail(Fault::Numeric);
    else
      r[a] = uint32_t(r[a]) % uint32_t(word(b));
    break;
  case Op::jmp:
    next = target(ins);
    break;
  case Op::jz:
    if (!r[a])
      next = target(ins);
    break;
  case Op::jnz:
    if (r[a])
      next = target(ins);
    break;
  case Op::call:
    if (t.depth == int(stack.size()))
      fail(Fault::Stack);
    else {
      stack[t.depth++] = next;
      next = target(ins);
    }
    break;
  case Op::ret:
    if (!t.depth) {
      if (manual)
        t.pc = -1;
      else
        schedule();
      return running();
    }
    next = stack[--t.depth];
    break;
  case Op::sel:
    s.indirect[a] = b;
    break;
  case Op::lkp_arr:
  case Op::store:
  case Op::lookup:
  case Op::interp: {
    int base = s.indirect[a];
    Word idx = word(b);
    if (base >= Constants) {
      if (base >= Constants + RegCount || idx >= Word(RegCount - (base - Constants)) ||
          ins.op == Op::lookup || ins.op == Op::interp) {
        fail(Fault::Address);
        break;
      }
      auto &cell = r[base - Constants + idx];
      if (ins.op == Op::store) {
        if (p.regs[base - Constants + idx].kind == "param")
          fail(Fault::Address);
        else
          cell = r[Out];
      } else
        r[Out] = cell;
      break;
    }
    auto view = buffer(base);
    if (!view.size) {
      fail(Fault::Address);
      break;
    }
    if (ins.op == Op::lookup || ins.op == Op::interp) {
      uint64_t phase = uint64_t(Phase(idx)) * view.size;
      unsigned k = phase >> DSP_PHASE_BITS;
      Sample v = view.data[k];
      if (ins.op == Op::interp) {
        Sample other = view.data[(k + 1) % view.size];
#if DSP_FIXED
        auto frac = uint32_t(Phase(phase));
        v = Sample(v + (((int64_t(other) - v) * int64_t(frac >> 1)) >> (DSP_PHASE_BITS - 1)));
#else
        v += (other - v) * Sample(Phase(phase)) / Sample(cycle);
#endif
      }
      put(Out, v);
    } else if (idx >= view.size || (ins.op == Op::store && !view.writable))
      fail(Fault::Address);
    else if (ins.op == Op::store) {
      if (std::isfinite(val(Out)))
        view.data[idx] = val(Out);
      else
        fail(Fault::Numeric);
    } else
      put(Out, view.data[idx]);
    break;
  }
  case Op::read:
    put(a, mem[Input + b][t.frame]);
    break;
  case Op::write:
    if (!std::isfinite(val(b)))
      fail(Fault::Numeric);
    else
      mem[Output + a][t.frame] = val(b);
    break;
  case Op::sample:
    put(a, sine(Phase(r[b])));
    break;
  case Op::adv:
    r[a] = advance(Phase(r[a]), Phase(word(b)));
    break;
  case Op::next: {
    auto phase = Phase(r[b]);
    auto step = Phase(word(c));
    put(a, sine(phase));
    r[b] = advance(phase, step);
    break;
  }
  case Op::tune: {
    double freq = value(b);
    if (!std::isfinite(freq))
      fail(Fault::Numeric);
    else
      r[a] = increment(freq, hz);
    break;
  }
  case Op::noise: {
    uint32_t z = r[b];
    if (!z)
      z = 1;
    z ^= z << 13;
    z ^= z >> 17;
    z ^= z << 5;
    r[b] = z;
#if DSP_FIXED
    put(a, fromWord(z));
#else
    put(a, Sample(z) / 2147483648. - 1.);
#endif
    break;
  }
  case Op::native: {
    auto k = kernels[a];
    if (charge(k->cost))
      put(b, k->group ? k->group(val(b), r.data() + c) : k->run(val(b), val(c)));
    break;
  }
  case Op::coeff:
    if (!std::isfinite(value(b)) || !std::isfinite(val(c)))
      fail(Fault::Numeric);
    else if (charge(80))
      coefficients(&r[a], value(b), decode(val(c)), hz);
    break;
  case Op::filter:
    put(a, biquad(val(a), &r[b], &r[c]));
    break;
  case Op::clear:
  case Op::copy:
  case Op::mix:
  case Op::gain:
  case Op::biquad: {
    View dst = buffer(a), src{};
    if (ins.op == Op::copy || ins.op == Op::mix) {
      src = buffer(b);
      if (src.size < dst.size) {
        fail(Fault::Address);
        break;
      }
    }
    if (!charge(dst.size * (ins.op == Op::biquad ? 6 : 1)))
      break;
    for (unsigned j = 0; j < dst.size; j++) {
      auto &v = dst.data[j];
      switch (ins.op) {
      case Op::clear:
        v = 0;
        break;
      case Op::copy:
        v = src.data[j];
        break;
      case Op::mix:
        v = add(v, src.data[j]);
        break;
      case Op::gain:
        v = scale(v, val(b));
        break;
      default:
        v = biquad(v, &r[b], &r[c]);
        break;
      }
      if (!std::isfinite(v)) {
        fail(Fault::Numeric);
        break;
      }
    }
    break;
  }
  case Op::frame:
    r[a] = t.frame;
    break;
  case Op::size:
    r[a] = frames;
    break;
  default:
    fail(Fault::PC);
    break;
  }
  if (t.fault == Fault::None) {
    if (size_t(next) >= p.code.size())
      fail(Fault::PC);
    else {
      t.pc = next;
      if (!single)
        goto dispatch;
    }
  }
  return running();
}
bool VM::run(int breakpoint) {
  while (running() && t.pc != breakpoint)
    execute(breakpoint >= 0);
  if (t.fault != Fault::None) {
    fallback();
    return false;
  }
  return true;
}
void VM::fallback() {
  outgoing.clear();
  for (int i = 0; i < p.outputs; i++) {
    auto dst = mem[Output + i].begin();
    if (p.inputs)
      std::copy_n(mem[Input + i % p.inputs].begin(), frames, dst);
    else
      std::fill_n(dst, frames, Sample{});
  }
}
bool VM::process(const float *const *input, float *const *output, int n, Hook e) {
  begin(n, e);
  if (t.fault != Fault::None)
    return false;
  for (int i = 0; i < p.inputs; i++)
    for (int j = 0; j < n; j++) {
      float x = input && input[i] ? input[i][j] : 0;
      mem[Input + i][j] = encode(std::isfinite(x) ? std::clamp(x, -1.f, 1.f) : 0.f);
    }
  bool ok = run();
  if (output)
    for (int i = 0; i < p.outputs; i++)
      if (output[i])
        for (int j = 0; j < n; j++)
          output[i][j] = float(decode(clip(mem[Output + i][j])));
  return ok;
}
// Host-only snapshots at block boundaries. Inputs and timed events travel separately.
std::vector<uint8_t> VM::snapshot() const {
  std::vector<uint8_t> bytes;
  snapshot(bytes);
  return bytes;
}
void VM::snapshot(std::vector<uint8_t> &bytes) const {
  bytes.clear();
  auto append = [&](const void *src, size_t size) {
    if (!size)
      return;
    size_t n = bytes.size();
    bytes.resize(n + size);
    std::memcpy(bytes.data() + n, src, size);
  };
  append(s.r.data(), sizeof(s.r));
  append(s.indirect.data(), sizeof(s.indirect));
  bytes.push_back(s.fresh);
  for (int i = 0; i < Buffers; i++)
    if (p.buffers[i].table.empty())
      append(mem[i].data(), mem[i].size() * sizeof(Sample));
}
bool VM::restore(std::span<const uint8_t> bytes) {
  if (bytes.size() != snapshot().size())
    return false;
  auto take = [&](void *dst, size_t length) {
    if (length)
      std::memcpy(dst, bytes.data(), length);
    bytes = bytes.subspan(length);
  };
  State tmp;
  take(tmp.r.data(), sizeof(tmp.r));
  take(tmp.indirect.data(), sizeof(tmp.indirect));
  tmp.fresh = bytes.front() != 0;
  bytes = bytes.subspan(1);
  for (size_t i = 0; i < bytes.size(); i += sizeof(Sample)) {
    Sample v;
    std::memcpy(&v, bytes.data() + i, sizeof(v));
    if (!std::isfinite(v))
      return false;
  }
  s = tmp;
  for (int i = 0; i < RegCount; i++)
    refresh(i);
  for (int i = 0; i < Buffers; i++)
    if (p.buffers[i].table.empty())
      take(mem[i].data(), mem[i].size() * sizeof(Sample));
  t = {};
  return true;
}
} // namespace dsp
