// Standalone host adapter. Only the disposable third take accepts writes.
// Run in a folder containing sections/ and full.pcm produced by smoke.sh.
#include "tape.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace mm160;
struct Files {
  FILE *files[3];
  static bool read(void *ctx, uint32_t id, uint32_t n, uint8_t *dst) {
    if (id == 0 || id > 3 || n >= 200) return false;
    auto f = static_cast<Files *>(ctx)->files[id - 1];
    return f && !std::fseek(f, long(n * pageBytes), SEEK_SET) &&
           std::fread(dst, 1, pageBytes, f) == pageBytes;
  }
  static bool write(void *ctx, uint32_t id, uint32_t n, const uint8_t *src) {
    auto f = static_cast<Files *>(ctx)->files[2];
    return id == 3 && n < 200 && f && !std::fseek(f, long(n * pageBytes), SEEK_SET) &&
           std::fwrite(src, 1, pageBytes, f) == pageBytes;
  }
  static bool sync(void *ctx, uint32_t id) {
    auto f = static_cast<Files *>(ctx)->files[2];
    return id == 3 && f && !std::fflush(f);
  }
  Store store() { return {this, 200, read, write, sync}; }
};
} // namespace
int main() {
  Files disk{{std::fopen("sections/take1.r15", "rb"), nullptr, std::tmpfile()}};
  auto index = std::fopen("sections/tape.bin", "rb");
  auto expected = std::fopen("full.pcm", "rb");
  assert(index && expected && disk.files[0] && disk.files[2]);
  Manifest m;
  assert(std::fread(m.bytes, 1, 24, index) == 24);
  std::fclose(index);
  Tape<1> tape(disk.store());
  assert(tape.restore(m) == Status::read && !tape.take());
  disk.files[1] = std::fopen("sections/take2.r15", "rb");
  assert(tape.restore(m) == Status::ok && !tape.active());
  assert(tape.play() == Status::ok && tape.service() == Status::ok);
  assert(tape.overdub(3) == Status::ok);
  // Deliberate off-centre marker in a new copy. No full-size PCM array.
  for (int pass = 0; pass < 3; pass++) {
    if (pass == 1) {
      tape.stop();
      assert(tape.take() == 3 && tape.play() == Status::ok && tape.service() == Status::ok);
    }
    if (pass == 2) {
      tape.stop();
      assert(tape.undo() == Status::ok && tape.take() == 2);
      assert(tape.play() == Status::ok && tape.service() == Status::ok);
    }
    assert(!std::fseek(expected, 2 * 96000 * 4, SEEK_SET));
    for (unsigned block = 0; block < 2000; block++) {
      Stereo buf[48];
      assert(std::fread(buf, sizeof(Stereo), 48, expected) == 48);
      for (unsigned j = 0; j < 48; j++) {
        const int offset = block == 200 && j == 17 ? 777 : 0;
        auto out = tape.tick({int16_t(pass == 0 ? offset : 0), 0});
        assert(out.l == buf[j].l + (pass < 2 ? offset : 0) && out.r == buf[j].r);
      }
      assert(tape.service(3) == Status::ok);
    }
  }
  tape.stop();
  std::fclose(expected);
  for (auto f : disk.files)
    std::fclose(f);
  puts("File-backed 1+1 pages, missing object, restore, new pass, replay and undo OK");
}
