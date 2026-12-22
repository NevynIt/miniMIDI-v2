// Unlimited-speed 64-page oracle. CRC32 of all 4000 ms, PCM16LE LRLR.
#include "bank.hpp"
#include "host.hpp"
#include "score.hpp"
using namespace r142;
using namespace r134;
static Slot slot;
static Reader reader;
static uint8_t page[Chunk];
int main() {
  auto io = host();
  unsigned baseline[4][8]{};
  puts("preset pattern notes attacks peak steals drops clip starved "
       "voicesAtEnd crc32");
  for (unsigned p = 0; p <= fileCount - waveCount; p++) {
    auto path = p ? patches[p - 1].name : "Tide.dspreset";
    for (unsigned mode = 0; mode < 4; mode++)
      for (unsigned n = 1; n <= (mode == 3 ? 1 : 8); n++) {
        assert(slot.prepare(reader, io, path, 0, 1, 56) == Error::ok);
        Stage stage{};
        assert(stage.activate(slot, 1));
        auto &player = slot.player;
        uint32_t crc = ~0u;
        for (unsigned ms = 0; ms < durationMs; ms++) {
          tick(stage, ms, Pattern(mode), n);
          for (unsigned j = 0; j < R12_PAGES && player.request(); j++) {
            auto q = player.cache.request;
            assert(slot.s.read(io, q, page) && slot.supply(1, q, page));
          }
          int16_t l[48], r[48], mix[96];
          stage.render48(l, r);
          for (unsigned j = 0; j < 48; j++) {
            mix[2 * j] = l[j];
            mix[2 * j + 1] = r[j];
          }
          crc = samples::update(crc, reinterpret_cast<uint8_t *>(mix),
                                sizeof mix);
        }
        crc = ~crc;
        auto &s = player.stats;
        printf("%s %u %u %u %u %u %u %u %u %u %08x\n", path, mode,
               mode == 3 ? 10 : n, s.attacks, s.peakVoices, s.steals, s.dropped,
               s.clipped, s.starved, player.active(), crc);
        assert(!s.starved && !s.dropped && !s.steals && !s.clipped &&
               !player.active());
        assert(s.attacks == (mode == 3 ? 10 : n));
        if (!p)
          baseline[mode][n - 1] = crc;
        if (p == 1)
          assert(crc == baseline[mode][n - 1]);
      }
  }
}
