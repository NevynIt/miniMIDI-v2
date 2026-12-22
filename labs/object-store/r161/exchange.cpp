#include "mm161.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <r158/project.hpp>
#include <r160/tape.hpp>
using namespace mm161;
namespace {
uint32_t listen(Project &p) {
  struct Reader {
    Project *project;
    bool available;
    static bool read(void *ctx, uint32_t id, uint32_t i, uint8_t *d) {
      auto &a = *static_cast<Reader *>(ctx);
      if (!id || id > 2 || i >= 200 || (!a.available && id == 2))
        return false;
      return a.project->read(id == 1 ? "take1.r15" : "take2.r15",
                             i * mm160::pageBytes, d, mm160::pageBytes);
    }
  } reader{&p, false};
  mm160::Manifest m{};
  assert(p.read("tape.bin", 0, m.bytes, 24));
  mm160::Tape<1> tape({&reader, 200, Reader::read, nullptr, nullptr});
  constexpr auto good = mm160::Status::ok;
  assert(tape.restore(m) == mm160::Status::read && !tape.active());
  reader.available = true;
  assert(tape.restore(m) == good && !tape.active() && tape.take() == 2);
  uint32_t both = 0;
  for (unsigned expected : {0x667e7f02u, 0x03c13e3fu}) {
    assert(tape.play() == good);
    uint32_t crc = ~0u;
    for (unsigned i = 0; i < 2000; ++i) {
      assert(tape.service() == good);
      for (unsigned j = 0; j < 48; ++j) {
        auto f = tape.tick({});
        crc = mm161::update(crc, reinterpret_cast<uint8_t *>(&f), 4);
      }
    }
    assert(~crc == expected);
    both ^= ~crc;
    tape.stop();
    if (tape.take() == 2)
      assert(tape.undo() == good);
  }
  return both;
}
void inspect(Project &p, unsigned target) {
  uint8_t bytes[r158::maxBytes];
  auto section = p.find("graph.pb");
  assert(section && section->size <= sizeof bytes &&
         p.read(section->name, 0, bytes, section->size));
  r158::Project scene;
  assert(r158::load(bytes, section->size, scene) == r158::Code::Ok);
  auto i = scene.find(101);
  assert(i < scene.count && scene.port[i].in.cables[2] == r158::bit(target));
  assert(listen(p) == (0x667e7f02 ^ 0x03c13e3f));
  uint8_t key;
  assert(p.read("part.bin", 2, &key, 1) && key == 67);
}
} // namespace
#ifdef __EMSCRIPTEN__
// Browser/Node exchange buffers are caller staging, never required in the
// voice.
static uint8_t input[1024 * 1024], output[1024 * 1024];
extern "C" uint8_t *start() { return input; }
extern "C" uint8_t *result() { return output; }
extern "C" unsigned edit(unsigned n) {
  Project p;
  assert(n <= sizeof input && p.open(input, n) == Status::ok);
  inspect(p, 1);
  Builder b(output, sizeof output, p.version() + 1);
  for (unsigned i = 0; i < p.count(); i++) {
    auto e = p.at(i);
    if (!strcmp(e->name, "graph.pb")) {
      uint8_t buf[r158::maxBytes];
      r158::Project scene;
      assert(e->size <= sizeof buf && p.read(e->name, 0, buf, e->size));
      assert(r158::load(buf, e->size, scene) == r158::Code::Ok);
      scene.port[scene.find(101)].in.cables[2] = r158::bit(10);
      assert(b.add(e->name, buf, r158::save(scene, buf, sizeof buf)));
    } else
      assert(b.copy(p, e->name));
  }
  return b.finish();
}
#else
#include "file.hpp"
int main(int argc, char **) {
  Project p;
  File f;
  if (argc == 1) {
    assert(f.open("USB.mmp") && p.open(f.source()) == Status::ok &&
           p.version() == 2);
    File joined;
    assert(joined.open("Relay.mmp", true));
    Builder b(joined.sink(), 3);
    for (unsigned i = 0; i < p.count(); ++i)
      assert(b.copy(p, p.at(i)->name));
    for (auto leaf : {"Tines.m159", "Kit.m159", "Cascade.m159", "song.bin",
                      "tape.bin", "take1.r15", "take2.r15"}) {
      File asset;
      assert(asset.open(leaf));
      auto src = asset.source();
      assert(b.add(leaf, src, 0, src.size));
    }
    r158::Graph graph;
    r158::Ticket port;
    assert(graph.attach({101, r158::Keys, r158::Path::Virtual}, {}, port) ==
           r158::Code::Ok);
    auto scene = graph.patch();
    scene.enabled |= r158::bit(10);
    scene.port[scene.find(101)].in.cables[2] = r158::bit(1);
    uint8_t buf[r158::maxBytes];
    assert(b.add("graph.pb", buf, r158::save(scene, buf, sizeof buf)));
    assert(b.finish() && joined.close());
    return 0;
  }
  File original;
  Project before;
  assert(original.open("Relay.mmp") &&
         before.open(original.source()) == Status::ok);
  assert(f.open("Return.mmp") && p.open(f.source()) == Status::ok);
  assert(p.version() == 4 && p.count() == 12 && p.count() == before.count());
  inspect(p, 10);
  for (unsigned i = 0; i < before.count(); ++i) {
    auto e = before.at(i);
    if (!strcmp(e->name, "graph.pb"))
      continue;
    auto other = p.find(e->name);
    assert(other && other->size == e->size);
    for (unsigned pos = 0; pos < e->size; pos += 512) {
      uint8_t a[512], b[512];
      auto n = std::min(e->size - pos, 512u);
      assert(before.read(e->name, pos, a, n) && p.read(e->name, pos, b, n) &&
             !memcmp(a, b, n));
    }
  }
  printf("MMP1 native -> WASM -> native %u B, PB01 channel 3 slot 1 -> 10, 11 "
         "sections byte-exact. Both players restored R160 overdub 667e7f02 and "
         "undo 03c13e3f.\n",
         p.bytes());
}
#endif
