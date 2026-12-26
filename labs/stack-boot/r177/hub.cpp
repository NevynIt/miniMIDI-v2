#include "sim.hpp"
#include "auto.hpp"
#include <fstream>
using namespace crossing;
static Engine p;
static Rig r(p);
static Auto h;
static void tick(unsigned n) {
  while (n--) {
    r.poll();
    assert(r.render(48));
    iso.consumed = iso.produced;
  }
}
int main() {
  std::ifstream in("inputs/common/reference/Crossing.mmp", std::ios::binary);
  std::vector<Byte> song{std::istreambuf_iterator<char>(in), {}};
  assert(p.open(mm161::Source::bytes(song.data(), song.size())));
  assert(r.start() && r.io.enable(Host) == Code::Ok);
  assert(!r.io.connected && !p.enabled);
  for (int i = 0; i < 165; i++)
    h.step(r);
  assert(h.phase == NoPanel);
  for (unsigned i = 4; i <= 7; i++) {
    int count = 0;
    unsigned prev = 0;
    for (int t = 0; t < 2400; t += 10) {
      auto v = light(Phase(i), t);
      count += v && !prev;
      prev = v;
    }
    assert(count == int(i) - 2);
  }
  sim::mount(1, 1, 2);
  sim::mount(2, 2, 4);
  sim::mount(3, 3, 3);
  sim::mount(4, 4, 0);
  for (int i = 0; i < 10; i++)
    h.step(r);
  assert(r.io.drive.pending);
  R163MockStatus ok;
  tuh_msc_complete_data_t done{&ok, fake::token};
  diskDone(3, &done);
  h.step(r);
  assert(h.phase == Phase::Ready && iso.mode && r.paint(0));
  auto u = r.io.devices.hub.usage();
  printf("native host alone, LED no APC and errors passed. %u nodes %u pipes "
         "%u B scratch %u ns periodic\n",
         u.nodes, u.pipes, u.reserved, u.ns);
  tick(4);
  assert(!r.peak);
  fake::rx[0] = {{9, 144, 63, 101}};
  fake::rx[1] = {{9, 144, 72, 93}};
  assert(r.io.prefetch(drive, 5) == Code::Ok);
  tick(12);
  assert(r.peak && fake::packets == 16);
  assert(r.paint(0));
  auto stale = fake::token;
  tuh_umount_cb(3);
  sim::mount(3, 3, 3);
  r.poll();
  assert(r.io.prefetch(drive, 7) == Code::Ok);
  done.user_arg = stale;
  diskDone(3, &done);
  assert(!r.io.drive.valid);
  done.user_arg = fake::token;
  diskDone(3, &done);
  assert(r.io.drive.valid);
  tud_mount_cb();
  fake::rx[4] = {{9, 144, 64, 100}};
  tick(24);
  assert(r.paint(1));
  fake::rx[0] = {{25, 144, 93, 127}};
  tick(1);
  h.step(r);
  assert(p.graph.muted() && !iso.mode);
  tick(2);
  h.step(r);
  assert(h.phase == Paused);
  assert(stick::select(r));
  extern int format();
  assert(format() == 0);
  for (int i = 0; i < 2; i++) {
    fake::rx[0] = {{25, 144, 91, 127}};
    tick(1);
    h.step(r);
    assert(h.phase == Phase::Read);
    h.step(r);
    assert(h.phase == Paused);
  }
  FATFS fs;
  FILINFO a, b;
  assert(f_mount(&fs, "", 1) == FR_OK && f_stat("CROSS00.MMP", &a) == FR_OK &&
         f_stat("CROSS01.MMP", &b) == FR_OK);
  assert(a.fsize > 90000 && a.fsize == b.fsize);
  printf("Synthetic FAT Save As twice, two CRC checked files %u B each\n",
         unsigned(a.fsize));
  f_mount(nullptr, "", 0);
  fake::rx[0] = {{25, 144, 93, 127}};
  tick(1);
  h.step(r);
  assert(!p.graph.muted());
  tuh_umount_cb(4);
  h.step(r);
  assert(h.phase == NoAudio);
  sim::mount(4, 4, 0);
  r.poll();
  h.step(r);
  assert(h.phase == Phase::Ready);
  tuh_umount_cb(1);
  h.step(r);
  assert(h.phase == NoPanel);
  printf("host APC + simulated piano + MSC read + audio, PIO MIDI, %u lamp "
         "packets, %u stereo packets, peak %u, stale read rejected, Panic, "
         "resume, reconnect passed\n",
         r.paints, fake::packets, r.peak);
}

extern "C" FRESULT f_mkfs(const TCHAR *, const MKFS_PARM *, void *, UINT);
int format() {
  unsigned char tmp[4096];
  MKFS_PARM parm{FM_FAT | FM_SFD, 1, 1, 64, 512};
  return f_mkfs("", &parm, tmp, sizeof tmp);
}
