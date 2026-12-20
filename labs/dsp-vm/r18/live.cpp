#include "live.hpp"
#include "band.hpp"
#include <algorithm>
#include <utility>

// Use the exact Studio loader in a private namespace. Its file-static IDs,
// defaults and effect never refer to a playing slot. No MIDI insert in R18.
namespace r18::staging {
namespace band {
void replaceChord(dsp::VM *vm) { delete vm; }
} // namespace band
#include "loader.hpp"
} // namespace r18::staging

namespace studio {
struct EditMemory {
  static bool compatible(const Fx &a, const Fx &b) {
    if (a.count != b.count)
      return false;
    for (unsigned i = 0; i < a.count; ++i) {
      auto &p = a.stages[i];
      auto &q = b.stages[i];
      if (p.kind != q.kind || p.kernel != q.kernel || p.cc != q.cc)
        return false;
    }
    return true;
  }
  static void carry(Fx &dest, const Fx &src) {
    for (unsigned i = 0; i < src.count; ++i)
      dest.stages[i].words[0] = src.stages[i].words[0];
  }
};
} // namespace studio
namespace dsp {
struct LiveAccess {
  static void carry(VM &into, const VM &from, uint64_t params) {
    // Preserve phase, envelope, indirect selectors and pole memory. Edited
    // parameter defaults belong to the incoming program. Subsequent CC wins.
    for (unsigned i = 0; i < RegCount; ++i)
      if (!((params >> i) & 1))
        into.s.r[i] = from.s.r[i];
    into.s.indirect = from.s.indirect;
    into.s.fresh = from.s.fresh;
    into.finished = from.finished;
  }
  static void prepare(VM &v) { v.prepare(Frames); }
  static void mirror(Rack &out, const Rack &in) {
    auto &o = out.instruments[0];
    auto &a = in.instruments[0];
    out.clock = in.clock;
    // Storage for the complete note and pedal ledger is reserved at staging.
    o.voices = a.voices;
    o.held = a.held;
    o.pedals = a.pedals;
    std::copy_n(in.shared[3].data(), 18, out.shared[3].data());
    for (unsigned i = 0; i < out.parts.size(); ++i) {
      out.parts[i].asleep = in.parts[i].asleep;
      out.parts[i].disabled = in.parts[i].disabled;
    }
  }
};
} // namespace dsp

namespace r18 {
using namespace dsp;
bool emptyBank(Rack &rack) {
  if (!rack.parts.empty() || !rack.instruments.empty())
    return false;
  auto &inst = rack.instruments.emplace_back();
  inst.bus = 3;
  inst.source = 1;
  inst.held.reserve(48);
  inst.pedals.reserve(32);
  inst.voices.resize(Voices);
  rack.shared[3].resize(3 * Voices);
  rack.parts.resize(Voices);
  for (unsigned i = 0; i < Voices; ++i) {
    rack.parts[i].group = 0;
    rack.parts[i].voice = i;
    rack.parts[i].asleep = true;
  }
  return true;
}

bool bind(Rack &rack, studio::Fx &fx, const band::Transfer &data, uint32_t &id) {
  namespace loader = staging::band;
  if ((data.slot != 1 && data.slot != 4) || data.size != data.expected ||
      !loader::install(rack, data.bytes, data.size, data.slot))
    return false;
  id = loader::image(data.slot - 1);
  if (data.slot == 4)
    fx = loader::custom;
  return true;
}

static bool sameLayout(const Program &a, const Program &b, uint64_t &params) {
  // An arbitrary private table needs a fresh voice. An operator may change
  // if its register bank agrees. The author still owns its musical meaning.
  for (int i = 0; i < Buffers; ++i) {
    const auto &u = a.buffers[i];
    const auto &v = b.buffers[i];
    if (u.storage != v.storage || u.name != v.name || u.size != v.size || (i != 3 && u.size))
      return false;
  }
  for (int i = 0; i < RegCount; ++i) {
    const auto &u = a.regs[i];
    const auto &v = b.regs[i];
    if (u.name != v.name || u.kind != v.kind || u.low != v.low || u.high != v.high || u.unit != v.unit ||
        u.cc != v.cc || u.curve != v.curve || u.curve != -1)
      return false;
    if (v.kind == "param")
      params |= uint64_t{1} << i;
  }
  return true;
}
static bool run(Rack &r, std::span<const E> events) {
  if (!r.begin(N, nullptr, events) || !r.run())
    return false;
  for (const auto &part : r.parts)
    if (part.disabled)
      return false;
  return true;
}
Live::Live(Rack &a, studio::Fx &x, uint32_t synth, uint32_t effect) : ids{synth, effect}, rack(a), fx(x) {
  rack.editContext = this;
  rack.onAttack = attack;
}
Live::~Live() {
  rack.onAttack = nullptr;
  rack.editContext = nullptr;
}
const char *Live::stage(unsigned mask, const band::Transfer *a, const band::Transfer *x) {
  auto status = state();
  if (status == State::Busy || status == State::Queued)
    return "Finish the pending switch first";
  next.reset();
  flag.store(State::Idle, std::memory_order_release);
  if (!mask || mask > Both || rack.parts.size() != Voices || rack.instruments.size() != 1 ||
      rack.shared[3].size() != 18)
    return "Select the six-voice A bank and bus X";
  auto edit = std::make_unique<Edit>();
  edit->mask = mask;
  if (mask & Synth) {
    if (!a || a->slot != 1)
      return "Expected Synth A in slot 1";
    edit->shadow = std::make_unique<Rack>();
    auto &test = *edit->shadow;
    emptyBank(test);
    if (!bind(test, edit->wet, *a, edit->ids[0]))
      return "Studio rejected Synth A. Check b3, hooks, size and native chain";
    test.reset();
    E note = {0, E::On, 1, 1, 60, 99};
    if (!run(test, {&note, 1}))
      return "Attack preflight fault";
    note.type = E::Off;
    if (!run(test, {&note, 1}))
      return "Release preflight fault";
    test.reset();
    edit->compatible = sameLayout(rack.parts[0].vm->program(), test.parts[0].vm->program(), edit->parameters);
  }
  if (mask & Effect) {
    // Branch 4 of the loader never accesses the rack.
    if (!x || x->slot != 4 || !bind(edit->shadow ? *edit->shadow : rack, edit->wet, *x, edit->ids[1]))
      return "Studio rejected bus X. Use one mono chain of up to four stages";
    edit->compatible &= studio::EditMemory::compatible(fx, edit->wet);
  }
  next = std::move(edit);
  flag.store(State::Ready, std::memory_order_release);
  return nullptr;
}
bool Live::discard() {
  if (state() != State::Ready)
    return false;
  next.reset();
  flag.store(State::Idle, std::memory_order_release);
  return true;
}
const char *Live::arm(uint64_t frame, Policy how, bool rollback) {
  auto status = state();
  const bool reverse = rollback && how == Future && policy == Future && status == State::Busy;
  if (status == State::Queued || (status == State::Busy && !reverse))
    return "Switch or release in progress";
  if (frame % N)
    return "Boundary must be a multiple of 64";
  if (rollback ? (!canUndo() || (status != State::Idle && !reverse)) : status != State::Ready)
    return rollback ? "No previous edit available or draft still staged" : "Stage a valid edit first";
  auto &edit = rollback ? *previous : *next;
  if (how == Transfer && !edit.compatible)
    return "State layouts differ. Use new notes or crossfade";
  if (how > Blend)
    return "Unknown transition";
  boundary = frame;
  policy = how;
  reverting = rollback;
  ++meter.requests;
  flag.store(State::Queued, std::memory_order_release);
  return nullptr;
}
void Live::jumped() {
  if (state() == State::Queued) {
    ++meter.skipped;
    flag.store(reverting ? (prior || tail ? State::Busy : State::Idle) : State::Ready,
               std::memory_order_release);
  }
}
void Live::exchange(int i) {
  auto &old = *previous->shadow;
  rack.parts[i].vm.swap(old.parts[i].vm);
  rack.parts[i].vm->connect(3, rack.shared[3].data(), i * 3);
  old.parts[i].vm->connect(3, old.shared[3].data(), i * 3);
}
void Live::attack(void *ctx, Part &part) {
  auto &live = *static_cast<Live *>(ctx);
  const auto bit = 1u << part.voice;
  live.oldSend &= ~bit;
  if (live.prior & bit) {
    live.exchange(part.voice);
    LiveAccess::prepare(*part.vm);
    live.prior &= ~bit;
  }
}
void Live::publish(uint64_t frame) {
  if (!reverting)
    previous.swap(next); // Defer destruction to the next control-side stage.
  auto &edit = *previous;
  undo = !reverting;
  if (reverting)
    ++meter.rolledBack;
  const bool carry = (policy == Transfer || (policy == Blend && edit.compatible));
  const bool keep = policy == Future;
  if (edit.mask & Synth) {
    auto &swap = *edit.shadow;
    if (policy == Blend)
      LiveAccess::mirror(swap, rack);
    for (unsigned i = 0; i < Voices; ++i) {
      auto &p = rack.parts[i];
      auto &v = *swap.parts[i].vm;
      // An inherited lane already holds the program to which we revert.
      if (keep && (prior & (1u << i))) {
        prior &= ~(1u << i);
        continue;
      }
      if (reverting)
        v.reset();
      if (keep && !p.asleep) {
        prior |= 1u << i;
        continue;
      }
      if (carry)
        LiveAccess::carry(v, *p.vm, edit.parameters);
      exchange(i);
      if (!carry && policy == Blend && rack.instruments[0].voices[i].mode == Voice::Tail) {
        rack.instruments[0].voices[i].mode = Voice::Idle;
        p.asleep = true;
      }
    }
    rack.reattack = !carry && policy == Blend;
    std::swap(ids[0], edit.ids[0]);
  }
  if (edit.mask & Effect) {
    if (reverting && !tail)
      edit.wet.reset();
    if (carry)
      studio::EditMemory::carry(edit.wet, fx);
    if (keep) {
      for (unsigned i = 0; i < Voices; ++i)
        if (!rack.parts[i].asleep)
          oldSend ^= 1u << i;
      tail = TailBlocks;
    }
    std::swap(fx, edit.wet);
    std::swap(ids[1], edit.ids[1]);
  }
  if (policy == Blend)
    fade = Fade;
  ++meter.applied;
  meter.committedAt = frame;
}
static Sample blend(Sample from, Sample to, int k) {
  return Sample((int(from) * (int(Fade) - 1 - int(k)) + int(to) * int(k)) / int(Fade - 1));
}
static int mix(const Rack &r, unsigned pos, uint8_t mask = 0xff) {
  int sum = 0;
  for (unsigned j = 0; j < Voices; ++j)
    if ((mask & (1u << j)) && !r.parts[j].asleep)
      sum += r.parts[j].vm->buffer(dsp::Output).data[pos];
  return sum;
}
bool Live::process(uint64_t frame, std::span<const E> events, Output &out, const Sample *send) {
  const auto status = state();
  bool changed = false;
  if (status == State::Queued) {
    if (frame > boundary)
      jumped();
    else if (frame == boundary) {
      publish(frame);
      changed = true;
    }
  }
  if (!run(rack, events))
    return false;
  const bool two = fade && (previous->mask & Synth);
  const bool bothFx = fade && (previous->mask & Effect);
  if (two && !run(*previous->shadow, events))
    return false;
  Sample other[N];
  for (unsigned i = 0; i < N; ++i) {
    int dry = mix(rack, i);
    int priorDry = two ? mix(*previous->shadow, i) : dry;
    unsigned k = Fade - fade + i;
    auto now = saturate(dry), old = saturate(priorDry);
    out.dry[i] = two ? blend(old, now, k) : now;
    int aux = send ? send[i] : 0;
    int before = tail ? mix(rack, i, oldSend) : 0;
    out.wet[i] = saturate((bothFx ? dry : two ? int(out.dry[i]) : dry - before) + aux);
    other[i] = saturate(tail ? before : priorDry + aux);
  }
  if (!fx.process(out.wet))
    return false;
  if (bothFx || tail) {
    if (!previous->wet.process(other))
      return false;
    for (unsigned i = 0; i < N; ++i)
      out.wet[i] = tail ? saturate(int(out.wet[i]) + other[i]) : blend(other[i], out.wet[i], Fade - fade + i);
  }
  if (fade)
    fade -= N;
  if (prior || oldSend) {
    for (unsigned i = 0; i < Voices; ++i)
      if (rack.parts[i].asleep) {
        if (prior & (1u << i)) {
          exchange(i);
          prior &= ~(1u << i);
        }
        oldSend &= ~(1u << i);
      }
  }
  if (tail && !oldSend)
    --tail;
  meter.inherited = prior;
  meter.fxOwners = oldSend;
  meter.rendering = fade;
  meter.oldFx = tail;
  if (changed)
    flag.store((prior || tail || fade) ? State::Busy : State::Idle, std::memory_order_release);
  else if (status == State::Busy && !(prior || tail || fade)) {
    State expected = State::Busy;
    flag.compare_exchange_strong(expected, State::Idle, std::memory_order_release);
  }
  return true;
}
} // namespace r18
