#include "dsp/rack.hpp"
namespace dsp {
bool Rack::audible(int i) const {
  auto &p = parts[i];
  return !p.disabled && !p.asleep;
}
void Rack::publish(int g, int v, Hook hook) {
  auto &inst = instruments[g];
  auto &voice = inst.voices[v];
  unsigned cell = inst.base + v * 3;
  auto *dst = shared[inst.bus].data() + cell;
  const Sample values[] = {midiLevel(std::max(0, voice.key)), midiLevel(voice.velocity),
                           hook == Hook::Attack ? encode(1) : Sample(0)};
  for (int j = 0; j < 3; j++) {
#ifndef DSP_CORE_ONLY
    const bool changed = dst[j] != values[j];
#endif
    dst[j] = values[j];
#ifndef DSP_CORE_ONLY
    if (onExternal)
      onExternal(context, {-1, inst.bus, int(cell) + j, 1}, eventIndex - 1, changed);
#endif
  }
  for (auto &part : parts)
    if (part.group == g && part.voice == v) {
      auto &vm = *part.vm;
      if (hook == Hook::Attack) {
        if (part.disabled) {
          auto old = vm.s;
          vm.reset();
          for (int i = 0; i < RegCount; i++)
            if (vm.p.regs[i].kind == "param") {
              vm.s.r[i] = old.r[i];
              vm.refresh(i);
            }
          part.disabled = false;
          part.started = false;
        }
        part.asleep = false;
        vm.finished = false;
      }
      part.pending = hook;
    }
}
namespace {
Message message(const Event &e) {
  unsigned status = e.type == Event::Raw ? unsigned(e.value)
                                         : (e.type == Event::On    ? 144
                                            : e.type == Event::Off ? 128
                                                                   : 176) +
                                               std::max(0, e.channel - 1);
  return {uint8_t(status),
          uint8_t(e.a),
          uint8_t(e.b),
          uint8_t(midiLength(status)),
          uint8_t(std::max(e.source, 1)),
          uint8_t(e.frame)};
}
int eventType(Message m) {
  return m.attack()        ? Event::On
         : m.release()     ? Event::Off
         : m.kind() == 176 ? Event::CC
                           : Event::Raw;
}
} // namespace
void Rack::handoff(int from) {
  auto &vm = *parts[from].vm;
  for (unsigned k = 0; k < vm.outgoing.count; k++) {
    auto m = vm.outgoing.get(k);
    if (!m.valid(vm.program().midiOutputs()))
      continue;
    for (auto &route : routes) {
      if (route.from != from || route.port != m.port)
        continue;
      if (route.input) {
        auto copy = m;
        copy.port = route.input;
        auto &input = parts[route.to].vm->incoming;
        if (input.append(copy)) {
#ifndef DSP_CORE_ONLY
          input.origins[input.count - 1] = vm.outgoing.origins[k];
#endif
        }
      } else if (eventType(m) != Event::Raw) {
        batch.push_back({route.to, m});
#ifndef DSP_CORE_ONLY
        batch.back().from = from;
        batch.back().record = k;
#endif
      }
    }
  }
}
void Rack::apply(const Event &e, int target, int voice) {
  if (e.type == Event::Raw) {
    auto m = message(e);
    int kind = eventType(m);
    if (kind != Event::Raw)
      apply({e.frame, kind, e.source, m.channel(), m.data1, m.data2}, target, voice);
    return;
  }
  if (e.type == Event::Control || e.type == Event::CC || e.type == Event::Trigger) {
    for (size_t j = 0; j < parts.size(); j++) {
      auto &p = parts[j];
      if (p.staged || (target >= 0 && p.group != target) ||
          (target < 0 && e.type == Event::CC && p.group >= 0 && instruments[p.group].routed))
        continue;
      if (p.group >= 0) {
        auto &i = instruments[p.group];
        if (e.type == Event::CC && ((i.source && e.source && i.source != e.source) ||
                                    (i.channel && e.channel && i.channel != e.channel)))
          continue;
      }
      auto &vm = *p.vm;
      if (e.type == Event::Trigger) {
        if (p.group < 0)
          p.pending = Hook(e.a);
      } else {
        auto set = [&](int reg, double value) {
#ifndef DSP_CORE_ONLY
          Word previous = vm.s.r[reg];
#endif
          vm.control(reg, value);
#ifndef DSP_CORE_ONLY
          if (onExternal)
            onExternal(context, {int(j), -1, reg, 1}, eventIndex - 1, previous != vm.s.r[reg]);
#endif
        };
        if (e.type == Event::Control) {
          if (p.definition == e.a && e.b < RegCount && vm.p.regs[e.b].kind == "param")
            set(e.b, e.value);
        } else
          for (int r = 0; r < RegCount; r++)
            if (vm.p.regs[r].cc == e.a) {
#ifdef MM_STUDIO
              // A normalized linear CC maps directly to Q15. Avoid a double
              // division per controller per voice on a preset change.
              auto& reg=vm.p.regs[r];
              if (reg.curve==-1 && reg.kind=="param" && reg.low==0 && reg.high==1) {
                vm.s.r[r]=toWord(midiLevel(e.b));
                vm.refresh(r);
                continue;
              }
#endif
              set(r, vm.mapped(r, e.b));
            }
      }
    }
    if (e.type != Event::CC || (e.a != 64 && e.a != 123 && e.a != 120))
      return;
  }
  for (int g = 0; g < int(instruments.size()); g++) {
    auto &inst = instruments[g];
    if ((target >= 0 && g != target) ||
        (target < 0 && inst.routed && e.type != Event::Panic && e.type != Event::Disconnect))
      continue;
    if (e.type != Event::Panic && ((inst.source && e.source && inst.source != e.source) ||
                                   (inst.channel && e.channel && inst.channel != e.channel)))
      continue;
    auto &voices = inst.voices;
    const int n = voices.size(), route = e.source * 32 + e.channel;
    auto &held = inst.held;
    auto &pedals = inst.pedals;
    auto pedal = std::find(pedals.begin(), pedals.end(), route);
    auto release = [&](int v) {
      auto &a = voices[v];
      a.mode = Voice::Tail;
      a.age = ++clock;
      publish(g, v, Hook::Release);
    };
    if (voice && (e.type == Event::On || e.type == Event::Off)) {
      if (voice > n)
        continue;
      auto &direct = voices[voice - 1];
      if (e.type == Event::On && e.b) {
        ++clock;
        direct = {Voice::Key, e.a, e.b, e.source, e.channel, clock, clock};
        publish(g, voice - 1, Hook::Attack);
      } else
        release(voice - 1);
      continue;
    }
    if (e.type == Event::On && e.b > 0 && held.size() < 48) {
      int free = -1, tail = -1, old = -1;
      for (int v = 0; v < n; v++) {
        auto &a = voices[v];
        if (!a.mode) {
          free = v;
          break;
        }
        if (a.mode == Voice::Tail && (tail < 0 || a.age < voices[tail].age))
          tail = v;
        if (old < 0 || a.age < voices[old].age)
          old = v;
      }
      int v = free >= 0 ? free : tail >= 0 ? tail : inst.oldest ? old : -1;
      uint64_t id = ++clock;
      held.push_back({e.source, e.channel, e.a, id});
      if (v < 0)
        continue;
      voices[v] = {Voice::Key, e.a, e.b, e.source, e.channel, id, id};
      publish(g, v, Hook::Attack);
    } else if (e.type == Event::Off || (e.type == Event::On && !e.b)) {
      auto match = std::find_if(held.begin(), held.end(), [&](const Held &h) {
        return h.key == e.a && h.source == e.source && h.channel == e.channel;
      });
      if (match == held.end())
        continue;
      for (int v = 0; v < n; v++)
        if (voices[v].id == match->id && voices[v].mode == Voice::Key) {
          if (pedal != pedals.end())
            voices[v].mode = Voice::Pedal;
          else
            release(v);
        }
      held.erase(match);
    } else if (e.type == Event::CC && e.a == 64) {
      if (e.b >= 64) {
        if (pedal == pedals.end() && pedals.size() < 32)
          pedals.push_back(route);
      } else if (pedal != pedals.end()) {
        pedals.erase(pedal);
        for (int v = 0; v < n; v++)
          if (voices[v].mode == Voice::Pedal && voices[v].source == e.source &&
              voices[v].channel == e.channel)
            release(v);
      }
    } else {
      // Panic, disconnect or an exhausted key ledger. A missing Note Off must not hang audio.
      auto matches = [&](int src, int ch) {
        return e.type == Event::Panic || e.type == Event::On ||
               ((!e.source || e.source == src) && (!e.channel || e.channel == ch));
      };
      std::erase_if(held, [&](auto &h) { return matches(h.source, h.channel); });
      std::erase_if(pedals, [&](int p) { return matches(p / 32, p % 32); });
      for (int v = 0; v < n; v++) {
        auto &a = voices[v];
        if (!a.mode || !matches(a.source, a.channel))
          continue;
        if (e.type == Event::CC && e.a == 123) {
          release(v);
          continue;
        }
        a.mode = Voice::Idle;
        publish(g, v, Hook::Stop);
      }
    }
  }
}

void Rack::reset() {
  for (auto &bus : shared)
    std::fill(bus.begin(), bus.end(), Sample{});
  for (auto &inst : instruments) {
    inst.held.clear();
    inst.pedals.clear();
    std::fill(inst.voices.begin(), inst.voices.end(), Voice{});
  }
  for (auto &p : parts) {
    p.vm->reset();
    p.disabled = p.started = false;
    p.asleep = p.group >= 0 && !instruments[p.group].continuous;
    p.pending = Hook::Count;
  }
  clock = 0;
  current = -1;
  count = frame = frames = scan = eventIndex = steps = 0;
  phase = End;
}
bool Rack::begin(int n, const float *const *input, std::span<const Event> list,
                 const Sample *const *nativeInput) {
  if (n < 1 || n > Frames || list.size() > MaxEvents || parts.empty())
    return false;
  int last = -1;
  for (auto &e : list) {
    if (e.frame < 0 || e.frame < last || e.frame >= n || e.type < 0 || e.type > Event::Raw ||
        e.source < 0 || e.source > 255 || e.channel < 0 || e.channel > 16 || e.a < 0 || e.a > 127 ||
        e.b < 0 || e.b > 127 || !std::isfinite(e.value) ||
        (e.type == Event::Trigger && (e.a < 1 || e.a > 3)))
      return false;
    if (e.type == Event::Raw && (e.value < 128 || e.value > 255 || e.value != std::trunc(e.value) ||
                                 !message(e).valid(255)))
      return false;
    last = e.frame;
  }
  std::copy(list.begin(), list.end(), events.begin());
  frames = n;
  count = list.size();
  steps = eventIndex = frame = scan = 0;
  phase = routes.empty() ? Setup : Sources;
  producer = -1;
  batch.clear();
  delivery = 0;
  for (int b = 0; b < Buffers; b++)
    if (streaming[b])
      std::fill_n(shared[b].data(), n, Sample{});
  auto copyInput = [&](int c, Sample *dst) {
    if (nativeInput && nativeInput[c]) {
      std::copy_n(nativeInput[c], n, dst);
      return;
    }
    for (int k = 0; k < n; k++) {
      float x = input && input[c] ? input[c][k] : 0;
      dst[k] = encode(std::isfinite(x) ? std::clamp(x, -1.f, 1.f) : 0.f);
    }
  };
  for (int c = 0; c < Channels; c++)
    if (inputBus[c] >= 0)
      copyInput(c, shared[inputBus[c]].data());
  for (auto &p : parts) {
    auto &vm = *p.vm;
    p.started = false;
    p.pending = Hook::Count;
    vm.prepare(n);
    auto &inputList = vm.incoming;
    inputList.clear();
    if (!p.disabled && (vm.p.midiInputs() || p.staged)) {
      for (auto &e : list) {
        if (p.staged && e.type == Event::Control && p.definition == e.a && e.b < RegCount)
          vm.control(e.b, e.value);
        if (e.type != Event::On && e.type != Event::Off && e.type != Event::CC &&
            e.type != Event::Raw)
          continue;
        auto m = message(e);
        if (m.port > vm.p.midiInputs() || (p.connected & (1u << m.port)))
          continue;
        if (p.staged && m.kind() == 176)
          vm.midi(m.data1, m.data2);
        if (inputList.append(m)) {
#ifndef DSP_CORE_ONLY
          auto &origin = inputList.origins[inputList.count - 1];
          origin = {};
          origin.input = int(&e - list.data());
#endif
        }
      }
    }
    for (int c = 0; c < vm.p.inputs; c++)
      copyInput(c, vm.mem[Input + c].data());
  }
  schedule();
  return true;
}
#if DSP_FIXED && DSP_NATIVE_CHAIN
// Coalesce dispatch only when every remaining sample call is register-local.
// Events, control hooks, postblock effects, stepping and limits retain VM ordering.
bool Rack::runChains() {
  if (eventIndex != count)
    return false;
  VM *lanes[MaxParts];
  unsigned n = 0;
  auto length = unsigned(frames - frame);
  for (auto &p : parts) {
    if (p.staged || p.disabled || p.asleep)
      continue;
    auto &v = *p.vm;
    if (v.finished)
      return false;
    if (v.hooks[int(Hook::Sample)] < 0)
      continue;
    if (!v.chain.count || length*v.chain.cost > unsigned(2048+512*frames)-v.t.cost)
      return false;
    lanes[n++] = &v;
  }
  // No events, shared access or branching remain. Finish each private
  // voice in declaration order, keeping the call list local to this loop.
  for (unsigned j = 0; j < n; ++j) {
    auto &vm = *lanes[j];
    const auto &chain = vm.chain;
#ifdef MM_STUDIO
    using Kernel = Sample (*)(Sample,Word*);
    extern bool studioChain(Kernel,Word*,Kernel,Word*,Kernel,Word*,Sample*,int);
    auto *c=chain.calls;
    auto& end=c[chain.count-1];
    if ((chain.count!=2 && chain.count!=3) ||
        !studioChain(c[0].run,c[0].base,chain.count==3?c[1].run:nullptr,c[1].base,
                     end.run,end.base,chain.output+frame,length))
#endif
    for (int i = frame; i < frames; ++i) {
      Sample x = chain.calls[0].run(0, chain.calls[0].base);
      for (unsigned k = 1; k < chain.count; ++k)
        x = chain.calls[k].run(x, chain.calls[k].base);
      chain.output[i] = x;
    }
    vm.invoke(Hook::Sample,frames-1);
    vm.s.r[X] = toWord(vm.chain.output[frames-1]);
    vm.t.pc = -1;
    vm.t.cost += length*vm.chain.cost;
    auto instructions = length*(vm.chain.count+2);
    vm.t.steps += instructions;
    steps += instructions;
  }
  frame = frames-1;
  phase = After;
  return true;
}
#endif
void Rack::schedule([[maybe_unused]] bool live) {
  current = -1;
  while (phase != End) {
    if (phase == Sources) {
      if (producer >= 0 && !parts[producer].disabled)
        handoff(producer);
      while (++producer < int(parts.size())) {
        auto &part = parts[producer];
        if (!part.staged || part.disabled)
          continue;
        auto &vm = *part.vm;
        vm.startPrepared(Hook::Count);
#ifndef DSP_CORE_ONLY
        vm.stepBase = steps;
#endif
        if (vm.running()) {
          current = producer;
          frame = vm.trace().frame;
          return;
        }
      }
      frame = 0;
      phase = Setup;
    }
    if (phase == Events) {
#ifndef DSP_CORE_ONLY
      if (frame > 0 && frame == until && std::none_of(parts.begin(), parts.end(), [](auto &p) {
            return !p.disabled && !p.asleep && p.vm->hooks[int(Hook::Sample)] >= 0;
          }))
        return;
#endif
      if (delivery < batch.size()) {
        auto &d = batch[delivery++];
        auto &m = d.message;
        apply({0, eventType(m), m.port, m.channel(), m.data1, m.data2}, d.group, m.voice);
        phase = Hooks;
      } else if (eventIndex < count && events[eventIndex].frame == frame) {
        apply(events[eventIndex++]);
        phase = Hooks;
      } else
        phase = Blocks;
      scan = 0;
    }
    while (scan < int(parts.size())) {
      int j = scan++;
      auto &p = parts[j];
      auto &vm = *p.vm;
      if (p.staged || p.disabled)
        continue;
      Hook h = Hook::Count;
      if (phase == Setup && vm.s.fresh) {
        h = Hook::Setup;
        vm.s.fresh = false;
      } else if (phase == Hooks && p.pending != Hook::Count) {
        if (vm.s.fresh) {
          vm.s.fresh = false;
          --scan;
          h = Hook::Setup;
        } else {
          h = p.pending;
          p.pending = Hook::Count;
        }
      } else if (!p.asleep) {
        if (phase == Blocks && !p.started) {
          h = Hook::Block;
          p.started = true;
        }
        if (phase == Samples)
          h = Hook::Sample;
        if (phase == After)
          h = Hook::Post;
      }
      if (h == Hook::Count)
        continue;
      vm.invoke(h, frame);
#ifndef DSP_CORE_ONLY
      vm.stepBase = steps - vm.t.steps;
#endif
      if (vm.running()) {
        current = j;
        return;
      }
    }
    scan = 0;
    if (phase == Setup || phase == Hooks) {
      if (phase == Hooks)
        for (auto &p : parts)
          if (p.group >= 0) {
            auto &i = instruments[p.group];
            if (!i.continuous && !i.voices[p.voice].mode)
              p.asleep = true;
          }
      phase = Events;
    } else if (phase == Blocks) {
#if DSP_FIXED && DSP_NATIVE_CHAIN
      if (live && runChains())
        continue;
#endif
      phase = Samples;
#ifndef DSP_CORE_ONLY
      if (frame == until && std::none_of(parts.begin(), parts.end(), [](auto &p) {
            return !p.disabled && !p.asleep && p.vm->hooks[int(Hook::Sample)] >= 0;
          }))
        return;
#endif
    } else if (phase == Samples) {
      for (auto &p : parts)
        if (p.group >= 0 && !p.asleep && p.vm->finished) {
          auto &inst = instruments[p.group];
          p.asleep = !inst.continuous;
          if (!inst.voices[p.voice].mode)
            continue;
          if (std::none_of(parts.begin(), parts.end(), [&](auto &b) {
                return p.group == b.group && p.voice == b.voice && !b.vm->finished && !b.disabled;
              }))
            instruments[p.group].voices[p.voice].mode = Voice::Idle;
        }
      if (frame + 1 == frames)
        phase = After;
      else {
        ++frame;
        phase = Events;
      }
    } else if (phase == After) {
      phase = End;
      frame = frames;
    }
  }
}
void Rack::fault(Part &p) {
  p.disabled = true;
  p.vm->fallback();
}
bool Rack::step(bool debug) {
  if (current < 0 && phase != End)
    schedule();
  if (current < 0)
    return false;
  auto &p = parts[current];
  auto &vm = *p.vm;
  if (vm.running()) {
    vm.step();
    if (p.staged)
      frame = vm.trace().frame;
    ++steps;
  }
  if (vm.trace().fault != Fault::None) {
    if (debug)
      return false;
    fault(p);
  }
  if (!vm.running())
    schedule();
  return current >= 0;
}
bool Rack::run(bool debug) {
#ifndef DSP_CORE_ONLY
  if (!active() && phase != End)
    schedule();
#endif
  while (active()) {
    auto &p = parts[current];
    unsigned before = p.vm->trace().steps;
    while (p.vm->running())
      p.vm->execute(false);
    steps += p.vm->trace().steps - before;
    if (p.vm->trace().fault != Fault::None) {
      if (debug)
        return false;
      fault(p);
    }
    schedule(!debug);
  }
  return true;
}
float Rack::output(int ch, int index) const {
  if (ch < 0 || ch >= Channels || index < 0 || index >= frames)
    return 0;
  double value = outputBus[ch] < 0 ? 0 : decode(shared[outputBus[ch]][index]);
  for (auto &p : parts)
    if (p.mix && !p.disabled) {
      auto &vm = *p.vm;
      int o = vm.p.outputs == 1 ? 0 : ch;
      if (o < vm.p.outputs)
        value += decode(vm.mem[Output + o][index]);
    }
  return float(std::clamp(value, -1., 1.));
}
} // namespace dsp
