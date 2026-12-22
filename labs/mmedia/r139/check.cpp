// Exercise the prepared folder fence alongside the original R138 gate.
#include "bankshield.hpp"
#include "card.hpp"
#include "model.hpp"
struct Checked : Model {
  BankShield guard{};
  bool put(unsigned l, const uint8_t *p, unsigned n) override {
    if (!writable() || !guard.permitted(*this, l, p, n))
      return false;
    for (unsigned j = 0; j < n; j++)
      memcpy(map[l + j].data(), p + j * 512, 512);
    return true;
  }
};
int main() {
  Model original;
  original.init(true);
  assert(original.start() && audit(original, true));
  original.writing = true;
  run(original, 6, false);
  Checked disk;
  disk.init(true);
  disk.map = original.map;
  auto &v = app.v;
  r142::Card job{};
  auto &g = disk.guard;
  assert(job.pathFor(BANK_ID) && !strcmp(job.path, BANK_DIR));
  assert(disk.start() && v.mount(disk) && job.source(v) && g.audit(v, true));
  unsigned expected = g.free - g.need;
  v.detach();
  disk.writing = true;
  assert(v.mount(disk, true) && g.reserve(v));
  Block zeros{};
  assert(!disk.put(g.root, zeros.data(), 1) &&
         !disk.put(g.data + 32, zeros.data(), 1));
  assert(!disk.put(g.fat, zeros.data(), 1) && !disk.put(0, zeros.data(), 1));
  assert(job.prepare(v, BANK_ID) && !v.handles && g.added);
  disk.writing = false;
  v.detach();
  assert(v.mount(disk) && job.verify(v, BANK_ID) && job.source(v));
  assert(g.audit(v, false) && g.free == expected && g.hint == expected);
  assert(!g.audit(v, true));
  printf("Protected FAT32, %u clusters. Original and 13 new files verified, "
         "duplicate refused.\n",
         g.need);
}
