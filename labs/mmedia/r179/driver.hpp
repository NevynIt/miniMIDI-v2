#include "banks.hpp"
#include "blocks.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
namespace sim {
using namespace mm179;
static Medium medium;
struct Disk {
  std::vector<B> bytes;
  U epoch = 1, reads = 0, writes = 0, flushes = 0, us = 0, fail = 0;
  bool flushFail = false, unplug = false;
  static bool transfer(void *p, bool write, U lba, unsigned count, B *b) {
    auto &f = *static_cast<Disk *>(p);
    assert(count && count <= 4 && lba + count <= f.bytes.size() / 512);
    auto data = f.bytes.data() + lba * 512;
    if (write) {
      assert(lba >= Medium::marker(0) / 512);
      if (++f.writes == f.fail) {
        memcpy(data, b, 127);
        return false;
      }
      memcpy(data, b, count * 512);
    } else {
      ++f.reads;
      memcpy(b, data, count * 512);
    }
    if (f.unplug)
      ++f.epoch;
    return true;
  }
  static bool sync(void *p) {
    auto &f = *static_cast<Disk *>(p);
    ++f.flushes;
    return !f.flushFail;
  }
  static bool submit(void *p, const B *c, B *b, unsigned n) {
    if (*c == 0x35)
      return !n && sync(p);
    assert((*c == 0x28 || *c == 0x2a) && n == 512u * c[8]);
    U a = U(c[2]) << 24 | U(c[3]) << 16 | U(c[4]) << 8 | c[5];
    static_cast<Disk *>(p)->us += 8500 * c[8];
    return transfer(p, *c == 0x2a, a - 65537, c[8], b);
  }
} disk;
MSC lun{&disk, 65537, Disk::submit};
Blocks sd{&disk, [](void *p) { return static_cast<Disk *>(p)->epoch; },
          Disk::transfer, Disk::sync};
Blocks usb{&lun,
           [](void *p) {
             return static_cast<Disk *>(static_cast<MSC *>(p)->ctx)->epoch;
           },
           MSC::transfer, MSC::sync};
Blocks *device;
void restart() {
  ++disk.epoch;
  assert(medium.mount(device->file(disk.bytes.size())));
}
std::vector<B> file(const char *name) {
  std::ifstream f(name, std::ios::binary);
  assert(f.good());
  return {std::istreambuf_iterator<char>(f), {}};
}
} // namespace sim
using sim::medium;
using sim::restart;
