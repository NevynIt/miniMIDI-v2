#include "fixture.hpp"
#include <cassert>
#include <cstdio>
int main() {
  for (bool patch : {false, true}) {
    auto f = std::fopen(patch ? "Tide.dspreset" : "TIDE.WAV", "wbx");
    assert(f);
    unsigned total = patch ? tide::small : tide::bytes;
    for (unsigned i = 0; i < total; i += 2048) {
      uint8_t bytes[2048];
      unsigned n = std::min(total - i, 2048u);
      assert(tide::generate(patch, i, bytes, n));
      assert(std::fwrite(bytes, 1, n, f) == n);
    }
    assert(std::fclose(f) == 0);
  }
}
