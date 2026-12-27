#include "support.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace bench;
using namespace minimidi::native;
extern "C" {
Prepare voice_prepare __attribute__((section(".voice")));
Stop voice_stop __attribute__((section(".voice")));
Process voice_pb __attribute__((noinline, section(".voice")));
Prepare cross_prepare __attribute__((section(".meter")));
Stop cross_stop __attribute__((section(".meter")));
Process cross_pb __attribute__((noinline, section(".meter")));
}
MINIMIDI_JOB_V1(voice, Synth, pb)
MINIMIDI_JOB_V1(cross, Meter, pb)

// Host catalogue projection. IDs are local to this fixture.
constexpr Target host{1, 1, 1};
constexpr Symbol helper[] = {{1, 10}};
constexpr Symbol voiceApi[] = {{2, 20}, {3, 21}, {4, 22}};
constexpr Symbol meterApi[] = {{5, 30}, {6, 31}, {7, 32}};
constexpr Import needs[] = {{{1, 10}, false}};
constexpr Module synth[] = {{host, Binding::direct, helper, {}},
                            {host, Binding::direct, voiceApi, needs}};
constexpr Module meter[] = {{host, Binding::context, meterApi, {}}};
static_assert(check(host, {synth + 1, 1}) == Error::missing);
static_assert(check({2, 1, 1}, synth) == Error::target);

Word readPrefix(const char *name, unsigned char (&dest)[2048]) {
  auto file = std::fopen(name, "rb");
  assert(file);
  auto size = std::fread(dest, 1, sizeof dest, file);
  assert(size && size < sizeof dest && std::feof(file));
  std::fclose(file);
  return Word(size);
}
int main() {
  // The two host links supply different helper addresses. Model a private
  // writable residence using copies of their extracted code sections.
  constexpr Word base = HELPER_BASE;
  assert(reinterpret_cast<std::uintptr_t>(&pulse) == base);
  alignas(64) unsigned char memory[2048]{};
  unsigned char prefix[2048]{};
  auto bytes = readPrefix("pulse.bin", prefix);
  unsigned char analysis[2048]{};
  auto length = readPrefix("meter.bin", analysis);
  Pool first{host, base + 1, base, sizeof memory, memory};
  Image a{host, base + 1, base, 2048, {prefix, bytes}};
  Pool second{host, base + 2, base + 4096, sizeof memory, memory};
  Image b{host, base + 2, base + 4096, 2048, {analysis, length}};
  assert((admit<Synth, 3>(synth, first, a, 3) == Error::ok));
  assert((admit<Synth, 3>(synth, first, a, 2) == Error::space));
  assert((admit<Meter, 1>(meter, second, b, 1) == Error::ok));
  Slot slot;
  memory[0] = 77;
  assert(slot.stage(first, b) == Error::target && memory[0] == 77);
  assert(slot.stage(first, a) == Error::ok);
  assert(!std::memcmp(memory, prefix, bytes));
  struct alignas(64) Cell {
    Synth job;
  };
  Cell jobs[3];
  Voice::Setup configs[] = {{3, 128}, {4, 128}, {5, 128}};
  Instance rows[3]{};
  for (unsigned i = 0; i < 3; ++i)
    rows[i] = {&jobs[i].job, &configs[i], voice_prepare, voice_stop};
  assert(slot.activate(rows) == Error::ok && slot.active());
  assert(slot.stage(second, b) == Error::busy);
  Pcm buses[3]{};
  unsigned hash = 0;
  for (unsigned block = 0; block < 2; ++block) {
    for (unsigned i = 0; i < 3; ++i) {
      auto &destination = buses[(block + i) % 3];
      Voice::Ports view{destination};
      assert(voice_pb(&jobs[i].job, block, &view) == 0);
      for (unsigned f = 0; f < 32; ++f) {
        int expected =
            (((block * 32 + f) * (3 + i)) % 256 < 128) ? 4096 : -4096;
        assert(destination.sample[f] == expected);
        hash = hash * 31 + unsigned(destination.sample[f]);
      }
    }
  }
  assert(!std::memcmp(memory, prefix, bytes));
  slot.stop();
  Voice::Ports old{buses[0]};
  assert(voice_pb(&jobs[0].job, 2, &old) == Word(Result::stopped));
  discard(buses[0]);

  unsigned count = 0;
  alignas(64) Meter analyzer;
  Crossings::Setup invalid{}, valid{&count};
  Instance row[] = {{&analyzer, &invalid, cross_prepare, cross_stop}};
  assert(slot.stage(second, b) == Error::ok &&
         slot.activate(row) == Error::init && !slot.active());
  row[0].setup = &valid;
  assert(slot.stage(second, b) == Error::ok && slot.activate(row) == Error::ok);
  assert(!std::memcmp(memory, analysis, length) && !memory[length]);
  Pcm window{};
  window.sample[31] = 1;
  Crossings::Ports in{window};
  assert(cross_pb(&analyzer, 0, &in) == 0 && count == 0);
  window = {};
  window.sample[3] = -1;
  window.sample[8] = 1;
  assert(cross_pb(&analyzer, 1, &in) == 0 && count == 2);
  slot.stop();
  std::printf("ok hash=%u crossings=%u job=%zu meter=%zu slot=%zu\n", hash,
              count, sizeof(Synth), sizeof(Meter), sizeof(Slot));
}
