// Host-only integration check on the verified fixture. Consume SQC1 directly.
// All data reads complete synchronously. No wall clock, hardware or audio sink.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "r04/project.hpp"
#include "instrument.hpp"
#include <cassert>
#include <cstdio>

static FILE *score;
static mini::Frame frame;

int main(int argc, char **argv) {
  assert(argc == 3);
  // Bind Ember after the native operator table initializes, as R12 does at load.
  // A file-scope Instrument can bind null kernels across translation units.
  static samples::Instrument player;
  mini::Sequencer song;
  mini::CueTrack cues;
  score = fopen(argv[1], "rb");
  assert(score && mini::score::load(
                      song, cues, [](void *p, unsigned n) { return fread(p, 1, n, score) == n; }));
  assert(fgetc(score) == EOF && fclose(score) == 0 && !song.transport().playing);

  alignas(4) uint8_t bytes[16384];
  auto index = fopen(argv[2], "rb");
  assert(index);
  const auto size = fread(bytes, 1, sizeof bytes, index);
  assert(fgetc(index) == EOF && fclose(index) == 0 && player.load(bytes, size));
  player.limit = 6;
  player.streamKBps = 800;
  player.wet = true;
  auto &map = player.index;
  FILE *files[12]{};
  assert(map.head->files == 12 && map.head->programs == 3 && map.head->zones == 10);
  uint8_t page[samples::PageBytes];
  for (unsigned i = 0; i < map.head->files; ++i) {
    auto &source = map.files[i];
    auto f = files[i] = fopen(map.text(source.name), "rb");
    if (!f)
      return 2;
    uint32_t crc = ~0u;
    while (auto n = fread(page, 1, sizeof page, f))
      crc = samples::update(crc, page, n);
    if (ferror(f) || ftell(f) != source.size || ~crc != source.crc)
      return 2;
  }
  auto read = [&](samples::Request q, uint8_t *dest) {
    assert(q.file < map.head->files && q.size <= sizeof page);
    auto f = files[q.file];
    return !fseek(f, q.offset, SEEK_SET) && fread(dest, 1, q.size, f) == q.size;
  };
  // R12's 56 pages split into 31 for starts and 25 for streaming.
  assert(player.cache.prime(map, 25, read) && player.cache.startCount == 10);
  song.attach({nullptr, [](void *, const mini::Output &o) {
                 assert(o.frame == frame); // This score aligns every event with a block boundary.
                 player.midi(o.midi.status, o.midi.a, o.midi.b);
               }});
  song.play();
  for (frame = 0; frame < 737280; frame += samples::Block) {
    song.advance(samples::Block);
    for (unsigned i = 0; player.request(); ++i) {
      auto q = player.cache.request;
      assert(i < 64 && read(q, page) && player.cache.supply(page, q.size));
    }
    player.tick();
    // The mono sources are centered. Send one copy to the test for byte comparison.
    assert(!memcmp(player.left, player.right, sizeof player.left));
    assert(fwrite(player.left, sizeof player.left, 1, stdout) == 1);
  }
  auto &s = player.stats;
  assert(s.attacks == 122 && !s.starved && !s.steals && !s.missing && !s.dropped && !s.clipped);
  assert(!player.active());
  for (auto f : files)
    fclose(f);
}
