#include "file.hpp"
#include "mm161.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <vector>
using namespace mm161;
constexpr Status ok = Status::ok;
struct Cut {
  Sink target;
  unsigned before, step = 0;
  Sink writer() {
    return {this, target.capacity,
            [](void *arg, uint32_t pos, const uint8_t *d, unsigned n) {
              auto &f = *static_cast<Cut *>(arg);
              if (f.step++ == f.before) {
                if (n > 1)
                  assert(f.target.write(f.target.ctx, pos, d, n / 2));
                return false;
              }
              return f.target.write(f.target.ctx, pos, d, n);
            },
            [](void *arg) {
              auto &f = *static_cast<Cut *>(arg);
              return f.step++ != f.before && f.target.sync(f.target.ctx);
            }};
  }
};
// All write boundaries including both syncs. A lost final acknowledgement
// may have published a complete new generation. Only a fresh read decides.
static void interrupted(Project &original, bool disk) {
  std::vector<uint8_t> second(original.bytes());
  unsigned old = 0, newer = 0;
  for (unsigned i = 0;; ++i) {
    File file;
    char name[32];
    std::snprintf(name, sizeof name, "cut%u.mmp", i);
    if (disk)
      assert(file.open(name, true));
    std::fill(second.begin(), second.end(), 0);
    Cut cut{disk ? file.sink() : Sink::bytes(second.data(), second.size()), i};
    Builder b(cut.writer(), 2);
    uint8_t keys[] = {60, 60, 67, 72};
    bool built = b.add("part.bin", keys, sizeof keys) &&
                 b.copy(original, "Wood.wav") && b.copy(original, "Dusk.wav") &&
                 b.copy(original, "LICENSE.txt") && b.finish();
    assert(built == (cut.step <= i));
    if (disk)
      assert(file.close() && file.open(name));
    Project p;
    int selected = -1;
    auto candidate =
        disk ? file.source() : Source::bytes(second.data(), second.size());
    assert(recover(p, original.source(), candidate, selected) == ok);
    assert(p.version() == unsigned(1 + selected));
    uint8_t note;
    assert(p.read("part.bin", 2, &note, 1));
    assert(note == (selected ? 67 : 65));
    for (auto id : {"Wood.wav", "Dusk.wav", "LICENSE.txt"})
      assert(p.find(id)->crc == original.find(id)->crc);
    if (disk) {
      assert(file.close());
      assert(!std::remove(name));
    }
    if (built) {
      assert(selected == 1);
      break;
    }
    if (selected)
      newer++;
    else
      old++;
  }
  printf("%s cuts=%u recovered old=%u complete new=%u\n",
         disk ? "file" : "memory", old + newer, old, newer);
}
static void mutations(Project &p) {
  auto src = p.source();
  std::vector<uint8_t> bytes(src.size);
  assert(src.read(0, bytes.data(), src.size));
  auto token = p.token();
  for (unsigned i = 0; i < bytes.size(); i += 509) {
    bytes[i] ^= 2;
    assert(p.open(bytes.data(), bytes.size()) == Status::badImage);
    bytes[i] ^= 2;
  }
  for (unsigned i = 0; i < bytes.size(); i += 1019)
    assert(p.open(bytes.data(), i) == Status::badImage);
  auto poison = [&](unsigned off, uint32_t v) {
    assert(src.read(0, bytes.data(), Header));
    put(bytes.data() + off, v);
    put(bytes.data() + Header - 4, ~update(~0u, bytes.data(), Header - 4));
    assert(p.open(bytes.data(), bytes.size()) == Status::badImage);
  };
  poison(12, 21);
  poison(16 + 36, 0);
  poison(16 + 40, UINT32_MAX);
  poison(16, 0x2f2e2e);
  assert(token == p.token() && p.live());
  for (auto s : {"", "/root", "./a", "a/..", "a//b", "a:b", "a\\b",
                 "abcdefghijklmnopqrstuvwxyz1234567890"}) {
    Builder b(bytes.data(), bytes.size());
    assert(!b.add(s, s, 1) && b.status == Status::badName && !b.finish());
  }
  Builder b(bytes.data(), bytes.size());
  assert(b.copy(p, "Dusk.wav") && !b.copy(p, "Dusk.wav") &&
         b.status == Status::full);
  Builder dup(bytes.data(), bytes.size());
  assert(dup.copy(p, "Wood.wav") && !dup.copy(p, "Wood.wav") &&
         dup.status == Status::duplicate);
  assert(!p.read("Wood.wav", UINT32_MAX, bytes.data(), 1));
  assert(!p.read("Dusk.wav", 0, nullptr, 1));
}
static void limits(Project &p) {
  Stream v;
  int16_t block[96];
  v.render(block, 48);
  for (int x : block)
    assert(x == 0);
  assert(v.load(p, "Wood.wav") == ok);
  assert(v.load(p, "Missing.wav") == Status::missing);
  assert(v.load(p, "part.bin") == Status::format);
  assert(v.load(p, "Dusk.wav", 60, sizeof v - 1) == Status::memory);
  assert(v.note(60, 103) == ok && v.frames() == 1600);
  assert(v.load(p, "Dusk.wav") == Status::busy);
  assert(v.note(64, 100) == Status::busy);
  assert(v.service() == ok);
  v.render(block, 48);
  assert(std::any_of(block, block + 96, [](int x) { return x; }));
  v.off(63);
  assert(v.active());
  v.off(60);
  v.render(block, 48);
  assert(v.active());
  v.render(block, 48);
  assert(!v.active());
  assert(v.load(p, "Dusk.wav", 60, sizeof v) == ok);
  assert(v.note(72, 103, 30000) == Status::bandwidth && !v.active());
  assert(v.note(60, 103, 30000) == ok);
  for (unsigned i = 0; i < 120; ++i)
    v.render(block, 48);
  assert(v.state == Status::underrun && v.underruns == 1 && !v.active());
  assert(v.load(p, "Dusk.wav") == ok && v.note(72, 103) == ok);
  assert(v.service() == ok);
  v.render(block, 48);
  auto stale = p.source();
  assert(p.open(stale) == ok);
  assert(v.service() == Status::lost && !v.active());
  assert(v.load(p, "Dusk.wav") == ok && v.note(60, 103) == ok);
  assert(v.service() == ok);
  v.render(block, 48);
  v.panic();
  v.render(block, 48);
  for (auto x : block)
    assert(!x);
  puts("CRC, truncation, bounds, stale handles, refused load and note, "
       "deadline miss, release, Panic and retry passed");
}
int main() {
  File file;
  assert(file.open("Night.mmp"));
  Project p;
  assert(p.open(file.source()) == ok);
  interrupted(p, false);
  interrupted(p, true);
  mutations(p);
  limits(p);
}
