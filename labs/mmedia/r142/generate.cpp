// Host comparison vectors. The board reads the original through Store instead.
#include "bank.hpp"
#include <cassert>
#include <cstdio>
#include <sampler/crc.hpp>
#include <vector>
using namespace r142;
static Prepare work;
static void save(const char *path, const std::vector<uint8_t> &b) {
  FILE *f = fopen(path, "wbx");
  assert(f);
  assert(fwrite(b.data(), 1, b.size(), f) == b.size() && !fclose(f));
  printf("%s %zu %08x\n", path, b.size(),
         ~samples::update(~0u, b.data(), b.size()));
}
int main() {
  std::vector<uint8_t> source(tide::bytes);
  assert(tide::generate(false, 0, source.data(), source.size()));
  save("TIDE.WAV", source);
  save("Tide.dspreset", {tide::preset, tide::preset + tide::small});
  for (unsigned i = 0; i < fileCount; i++) {
    std::vector<uint8_t> reference;
    for (unsigned block : {2048u, 509u, 1536u, 17u}) {
      std::vector<uint8_t> out;
      unsigned pos = 512;
      auto read = [&](unsigned at, uint8_t *d, unsigned n) {
        assert(at == pos && n <= block && at + n <= source.size());
        memcpy(d, source.data() + at, n);
        pos += n;
        return true;
      };
      auto write = [&](const uint8_t *p, unsigned n) {
        assert(n && n <= 2048);
        out.insert(out.end(), p, p + n);
        return true;
      };
      assert(prepareFile(
          work, i, read, write, [] { return true; }, block));
      assert(out.size() == length(i));
      if (i < waveCount)
        assert(pos == tide::bytes);
      if (!i)
        for (unsigned j = 0; j < tide::frames * 2; j++)
          assert(!memcmp(&source[513 + 3 * j], &out[512 + 2 * j], 2));
      if (reference.empty())
        reference = out;
      else
        assert(reference == out);
    }
    save(name(i), reference);
  }
  fprintf(stderr, "Tide + prepared %u + %u = %u B, Prepare %zu B\n",
          tide::bytes + tide::small, estimate(),
          tide::bytes + tide::small + estimate(), sizeof(Prepare));
}
