// Fixed score, matching checksums. Compare just the MIDI work first, then include a full rack.
#include "dsp/rack.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <cstddef>
#include <new>
// Test executable only. Account for ordinary C++ allocations, excluding
// allocator bookkeeping, the process stack and any host audio/UI storage.
namespace {
struct alignas(std::max_align_t) Header {
  size_t size;
};
size_t used = 0, high = 0, allocations = 0;
} // namespace
void *operator new(size_t size) {
  if (size > SIZE_MAX - sizeof(Header))
    throw std::bad_alloc();
  auto *h = static_cast<Header *>(std::malloc(size + sizeof(Header)));
  if (!h)
    throw std::bad_alloc();
  h->size = size;
  used += size;
  ++allocations;
  high = std::max(high, used);
  return h + 1;
}
void operator delete(void *p) noexcept {
  if (p) {
    auto *h = static_cast<Header *>(p) - 1;
    used -= h->size;
    std::free(h);
  }
}
void operator delete(void *p, size_t) noexcept { ::operator delete(p); }
void *operator new[](size_t size) { return ::operator new(size); }
void operator delete[](void *p) noexcept { ::operator delete(p); }
void operator delete[](void *p, size_t) noexcept { ::operator delete(p); }

using namespace dsp;
using Clock = std::chrono::steady_clock;
static uint64_t guard;
static constexpr int frames = 48;
constexpr auto each = R"(.in midi keys
.out midi chord
.group m auto midi
block:
  each m,keys,notes
    iadd m.key,2
    emit chord,m
    iadd m.key,4
    emit chord,m
    iadd m.key,3
    emit chord,m
  end
  ret
)";
constexpr auto direct = R"(.in midi keys
.out midi chord
.group m auto midi
.index cursor auto 0
.index remaining auto 0
block:
  mcount remaining
  lit cursor,0
loop:
  jz remaining,done
  mload m,cursor
  inc cursor
  dec remaining
  mmatch x,m,1
  jz x,loop
  iadd m.key,2
  emit chord,m
  iadd m.key,4
  emit chord,m
  iadd m.key,3
  emit chord,m
  jmp loop
done:
  ret
)";
static Program compile(const char *text) {
  auto a = assemble(text);
  if (!a) {
    std::puts(a.error.c_str());
    std::exit(1);
  }
  return std::move(a.program);
}
static uint64_t checksum(const MidiBuffer &out) {
  uint64_t x = out.count;
  for (unsigned j = 0; j < out.count * 4; j++)
    x = 31 * x + out.word(j);
  return x;
}
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static void
nativeFilter(const MidiBuffer &in, MidiBuffer &out) {
  out.clear();
  for (unsigned i = 0; i < in.count; i++) {
    auto m = in.get(i);
    if ((m.status & 240) != 128 && (m.status & 240) != 144)
      continue;
    int pitch = m.data1;
    for (int delta : {2, 6, 9}) {
      m.data1 = pitch + delta;
      out.append(m);
    }
  }
}
template <class F> void measure(const char *label, int n, F work) {
  std::array<double, 7> samples;
  for (auto &x : samples) {
    auto before = Clock::now();
    for (int i = 0; i < n; i++)
      guard += work(i);
    x = std::chrono::duration<double, std::nano>(Clock::now() - before).count() / n;
  }
  std::sort(samples.begin(), samples.end());
  std::printf("%-26s %9.1f ns/window\n", label, samples[3]);
}
// Give a native detector and the assembly the same two syllables, tremolo value
// and held key. Include writes to stereo and both MIDI ports in each timing.
struct Detector {
  Sample level = 0;
  unsigned hold = 0, last = 0;
  bool active = false;
  Sample left[frames]{}, right[frames]{};
  MidiBuffer output;
  Detector() { output.reserve(64); }
  static unsigned seven(Sample x) {
    return unsigned(std::clamp(double(decode(x)), 0., 1.) * 127 + .5);
  }
  void render(const Sample *mic) {
    output.clear();
    unsigned value = 0;
    for (int i = 0; i < frames; i++) {
      auto x = mic[i];
      auto magnitude = x < 0 ? sub(0, x) : x;
      level = scale(level, encode(.996));
      if (seven(magnitude) > seven(level))
        level = magnitude;
      value = seven(level);
      left[i] = right[i] = scale(x, encode(.65));
      if (active) {
        if (hold)
          --hold;
        else if (value < 4) {
          output.append({128, 36, 0, 3, 1});
          active = false;
        }
      } else if (value >= 15) {
        output.append({144, 36, uint8_t(value), 3, 1});
        active = true;
        hold = 1440;
      }
    }
    if (value != last) {
      output.append({176, 74, uint8_t(value), 3, 2});
      last = value;
    }
  }
};
static void mixed() {
  std::ifstream src("examples/vocal.rack");
  std::string text(std::istreambuf_iterator<char>(src), {});
  auto pos = text.find(".in midi");
  const auto source = text.substr(pos, text.find("@part Pulse") - pos);
  VM vm(compile(source.c_str()));
  // Alternative cut at the envelope. Carry a frame lane across two calls.
  auto cut = source.find("  jz gate");
  auto dspText = source.substr(0, cut);
  dspText.erase(0, dspText.find(".in audio"));
  dspText.replace(dspText.find(".out midi"), dspText.find(".shared") - dspText.find(".out midi"),
                  ".out audio envelope\n");
  dspText.erase(dspText.find("  make lamp"),
                dspText.find("  lkp_arr i0") - dspText.find("  make lamp"));
  dspText.insert(dspText.find("  lkp_arr i0"), "  ret\nblock:\n");
  dspText += "  write envelope,level\n  ret\n";
  auto mspText = source.substr(0, source.find("  lkp_arr i0")) +
                 "  ret\nsample:\n  read x,mic\n  to7 intensity,x\n" + source.substr(cut);
  mspText.erase(mspText.find(".out audio"), mspText.find(".out midi") - mspText.find(".out audio"));
  VM audio(compile(dspText.c_str())), notes(compile(mspText.c_str()));
  for (auto *v : {&vm, &notes}) {
    v->incoming.append({144, 60, 104, 3, 1});
    v->begin(frames);
    if (!v->run())
      std::abort();
    v->incoming.clear();
  }
  auto *mic = vm.buffer(Input).data;
  Detector native;
  auto input = [&](int i) {
    mic[30] = i % 200 == 0 ? encode(.4) : i % 200 == 100 ? encode(.88) : 0;
  };
  auto simulate = [&](int i) {
    input(i);
    vm.begin(frames);
    if (!vm.run())
      std::abort();
    return vm.outgoing.count + toWord(vm.buffer(Output).data[i % frames]);
  };
  auto pair = [&](int i) {
    auto *samples = audio.buffer(Input).data;
    samples[30] = i % 200 == 0 ? encode(.4) : i % 200 == 100 ? encode(.88) : 0;
    audio.begin(frames);
    if (!audio.run())
      std::abort();
    std::copy_n(audio.buffer(Output + 2).data, frames, notes.buffer(Input).data);
    notes.begin(frames);
    if (!notes.run())
      std::abort();
    return notes.outgoing.count + toWord(audio.buffer(Output).data[i % frames]);
  };
  auto compiled = [&](int i) {
    input(i);
    native.render(mic);
    return native.output.count + toWord(native.left[i % frames]);
  };
  for (int i = 0; i < 400; i++) {
    simulate(i);
    compiled(i);
    pair(i);
    if (checksum(notes.outgoing) != checksum(native.output) ||
        !std::equal(native.left, native.left + frames, audio.buffer(Output).data) ||
        !std::equal(native.right, native.right + frames, audio.buffer(Output + 1).data) ||
        checksum(vm.outgoing) != checksum(native.output) ||
        !std::equal(native.left, native.left + frames, vm.buffer(Output).data) ||
        !std::equal(native.right, native.right + frames, vm.buffer(Output + 1).data)) {
      std::fprintf(stderr, "Vocal mismatch in tick %d\n", i);
      std::exit(1);
    }
  }
  measure("native vocal", 4000, compiled);
  measure("VM vocal", 4000, simulate);
  measure("split vocal", 4000, pair);
}
static void sink() {
  VM vm(compile(".in midi keys\n.group m auto midi\nblock:\n each m,keys,attack\n jne "
                "m.key,C7,skip\n action 1\nskip:\n end\n ret"));
  for (int i = 0; i < 8; i++)
    vm.incoming.append({144, uint8_t(90 + i), 96, 3, 1});
  unsigned calls = 0;
  auto count = [](void *context, uint32_t value) { *static_cast<unsigned *>(context) += value; };
  vm.onAction = count;
  vm.actionContext = &calls;
  auto filter = [&](int) {
    for (unsigned j = 0; j < vm.incoming.count; j++) {
      auto m = vm.incoming.get(j);
      if (m.attack() && m.data1 == 96)
        vm.onAction(vm.actionContext, 1);
    }
    return calls;
  };
  auto run = [&](int) {
    vm.begin(frames);
    if (!vm.run())
      std::abort();
    return calls;
  };
  if (filter(0) != 1 || run(0) != 2 || vm.outgoing.capacity())
    std::abort();
  measure("native C7 sink", 10000, filter);
  measure("VM C7 sink", 10000, run);
}
static void chain() {
  for (int hops : {1, 3, 6}) {
    Rack r;
    std::string code;
    for (int j = 0; j < hops; j++) {
      auto id = std::to_string(j);
      code += "@part P" + id +
              " - mute\n.in midi a\n.out midi b\n.group m auto midi\nblock:\n each m,a\n inc "
              "m.key\n emit b,m\n end\n ret\n";
      if (j)
        code += "@route P" + std::to_string(j - 1) + ".b P" + id + ".a\n";
    }
    if (!r.add(code)) {
      std::fprintf(stderr, "%s\n", r.error.c_str());
      std::exit(1);
    }
    Event strike[]{{30, Event::On, 1, 1, 60, 110}};
    auto run = [&](int) {
      if (!r.begin(frames, nullptr, strike) || !r.run())
        std::abort();
      return r.parts.back().vm->outgoing.get(0).data1;
    };
    if (run(0) != 60 + hops)
      std::abort();
    measure(("chain " + std::to_string(hops) + " stages").c_str(), 4000, run);
  }
}
// A record count as the sample count wastes one dispatch on an empty
// window and cannot clock a mixed program independently of its audio rate.
static void sampleAlternative(const MidiBuffer &input, const MidiBuffer &reference) {
  VM vm(compile(R"(.in midi keys
.out midi chord
.group m auto midi
sample:
  frame x
  mcount y
  isub y,x
  jz y,done
  mload m,x
  mmatch y,m,1
  jz y,done
  iadd m.key,2
  emit chord,m
  iadd m.key,4
  emit chord,m
  iadd m.key,3
  emit chord,m
done:
  ret
)"));
  vm.incoming = input;
  auto run = [&](int i) {
    vm.begin(std::max(1u, vm.incoming.count));
    if (!vm.run())
      std::abort();
    return vm.outgoing.word(i % 21 * 4);
  };
  run(0);
  if (checksum(vm.outgoing) != checksum(reference))
    std::abort();
  measure("one frame per record", 10000, run);
  vm.incoming.clear();
  measure("one frame idle", 10000, run);
  if (vm.outgoing.count)
    std::abort();
}
int main() {
  sink();
  mixed();
  chain();
  VM sugar(compile(each)), manual(compile(direct));
  MidiBuffer reference;
  reference.reserve(64);
  for (unsigned k = 0; k < 8; k++) {
    Message m{uint8_t(k == 3  ? 176
                      : k < 4 ? 144
                              : 128),
              uint8_t(60 + k % 4),
              uint8_t(k < 4 ? 100 : 0),
              3,
              1,
              uint8_t(k * 4)};
    sugar.incoming.append(m);
    manual.incoming.append(m);
  }
  nativeFilter(sugar.incoming, reference);
  sampleAlternative(sugar.incoming, reference);
  for (VM *v : {&sugar, &manual}) {
    v->begin(frames);
    if (!v->run() || checksum(v->outgoing) != checksum(reference))
      return 1;
    std::printf("%zu bytes of instructions, %u steps, %zu bytes MIDI storage\n",
                v->program().code.size() * 4, v->trace().steps,
                (v->incoming.storage.size() + v->outgoing.storage.size()) * sizeof(Sample));
  }
  measure("native triads", 20000, [&](int i) {
    nativeFilter(sugar.incoming, reference);
    return reference.word(i % 21 * 4);
  });
  for (VM *v : {&sugar, &manual}) {
    measure(v == &sugar ? "each triads" : "manual triads", 10000, [&](int i) {
      v->begin(frames);
      if (!v->run())
        std::abort();
      return v->outgoing.word(i % 21 * 4);
    });
    v->incoming.clear();
    measure(v == &sugar ? "each idle" : "manual idle", 20000, [&](int) {
      v->begin(frames);
      v->run();
      return v->trace().steps;
    });
  }
  for (const char *file : {"harmony", "vocal", "pulse", "keys"}) {
    auto baseline = used;
    high = used;
    Rack r;
    std::ifstream src(std::string("examples/") + file + ".rack");
    if (!r.add(std::string(std::istreambuf_iterator<char>(src), {})))
      return 1;
    src.close();
    auto peak = high - baseline;
    auto image = r.package();
    auto beforeLoad = used;
    high = used;
    Rack loaded;
    if (!loaded.loadPackage(image))
      return 1;
    std::printf(
        "%s: %zu bytes packaged, assembly peak %zu, load peak %zu, ready %zu, rack object %zu\n",
        file, image.size(), peak, high - beforeLoad, used - beforeLoad, sizeof(Rack));
    for (int n : {48, 64, 128}) {
      float wave[Frames] = {};
      const float *input[Channels] = {wave};
      auto mark = allocations;
      unsigned missed = 0;
      double worst = 0;
      for (int i = 0; i < 1000; i++) {
        Event e{0, i % 160 == 0 ? Event::On : Event::Off, 1, 1, 60, 96};
        wave[30] = (i % 160 == 0) ? .65f : 0;
        auto before = Clock::now();
        if (!r.begin(n, input, {&e, i % 80 == 0 ? 1u : 0u}) || !r.run())
          return 1;
        double us = std::chrono::duration<double, std::micro>(Clock::now() - before).count();
        worst = std::max(worst, us);
        missed += us > n * 1e6 / 48000;
        if (std::any_of(r.parts.begin(), r.parts.end(), [](auto &p) { return p.disabled; }))
          return 1;
      }
      std::printf("  %d frames peak %.1f us misses %u/1000\n", n, worst, missed);
      if (allocations != mark) {
        std::fprintf(stderr, "Heap allocation during playback\n");
        return 1;
      }
      r.reset();
    }
  }
  std::printf("check %llu\n", (unsigned long long)guard);
}
