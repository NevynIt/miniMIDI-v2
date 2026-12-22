#include "answer.hpp"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace r101;
using namespace r105;
enum Case {
  Good,
  Missing,
  Crc,
  WrongBar,
  Restart,
  TooLate,
  Scene,
  Panic,
  Stop,
  Muted,
  NoWorker
};

struct Rig {
  Digital port;
  r97::Speaker<Digital> sink{port};
  Player<Digital> player{sink};
  Answer delta;
  int16_t blockSamples[96]{};
  void run() {
    player.service();
    player.score();
    delta.before(player.p.m);
    player.p.m.render(blockSamples, 48);
    delta.meters(player.p.m);
  }
  void reply(Case mode) {
    auto &w = delta.wire;
    if (w.state != Exchange::Posted)
      return;
    if (mode == Missing) {
      w.state = Exchange::Failed;
      return;
    }
    bool ask = w.packet.kind == halo::Ask;
    if (ask && mode == TooLate &&
        int32_t(delta.client.boundary - player.p.m.frames) > 48)
      return;
    auto p = halo::compose(w.packet, ask && mode == Restart ? 53 : 52);
    if (ask) {
      if (mode == Crc)
        p.notes[0].key ^= 7;
      if (mode == WrongBar) {
        ++p.tag.bar;
        halo::seal(p);
      }
    }
    w.packet = p;
    w.state = Exchange::Returned;
  }
};

unsigned rehearsal(Case mode) {
  Rig rig;
  auto &d = rig.delta;
  auto &x = rig.player;
  auto &m = x.p.m;
  x.init();
  m.frames = 0xffff0000; // also exercise rollover
  d.enabled = mode != NoWorker;
  assert(x.start(0));
  std::vector<int16_t> audio;
  for (unsigned f = 0; f < endFrame; f += block) {
    if (f == 156000 && mode == Scene)
      m.launch(2, 0);
    if (f == 204000 && mode == Panic)
      rig.sink.panic();
    if (f == 204000 && mode == Stop)
      x.finish(false);
    if (f == 204000 && mode == Muted)
      d.enabled = false;
    rig.run();
    rig.reply(mode);
    if (f == 198000 && (mode == Panic || mode == Stop || mode == Muted)) {
      assert(d.ons == 1 && d.offs == 0);
      x.release(0);
      assert(d.pitch == 74);
      bool retained = false;
      for (auto &v : m.voice)
        retained |= v.src == live::Music::delta && v.held;
      assert(retained);
    }
    audio.insert(audio.end(), rig.blockSamples, rig.blockSamples + 96);
    if (f == 204000 && (mode == Panic || mode == Stop || mode == Muted)) {
      assert(d.cancelled && d.ons == 1 && d.offs == 1);
      for (auto &v : m.voice)
        assert(v.src != live::Music::delta || !v.held);
      if (mode != Muted)
        assert(!d.sounding && !d.held && !m.seq.transport().playing);
      if (mode == Panic)
        assert(!x.start(rig.sink.stamp().epoch));
      return 0;
    }
    if (f >= 384000 && f < 576000)
      assert(!m.seq.head(0).enabled && !m.seq.head(1).enabled);
    else
      assert(m.seq.head(0).enabled && m.seq.head(1).enabled);
  }
  rig.run();
  assert(!d.sounding && !d.held && !m.drops && !x.showing && x.completed == 1);
  assert(!m.seq.transport().playing && m.attacks.hits[1] == 109);
  auto bytes = reinterpret_cast<const Byte *>(audio.data());
  unsigned crc = mmb1::crc32(bytes, audio.size() * 2);
  if (mode == Good) {
    assert(d.asked == 1 && d.accepted == 1 && d.ons == 4 && d.offs == 4 &&
           d.faults == 0);
    printf("Halo stereo=%08x first198000=%08x bars", crc,
           mmb1::crc32(bytes, 4 * 198000));
    for (unsigned i = 0; i < 8; i++)
      printf(" %08x", mmb1::crc32(bytes + i * 384000, 384000));
    puts("");
  } else {
    assert(!d.ons && !d.offs);
    if (mode == Scene)
      assert(d.cancelled && d.accepted == 1);
    else if (mode != NoWorker)
      assert(d.faults && !d.accepted);
    assert(crc == 0x2e57a821);
  }
  return crc;
}
int main() {
  assert(rehearsal(Good) != 0x2e57a821);
  for (auto mode : {Missing, Crc, WrongBar, Restart, TooLate, Scene, NoWorker,
                    Panic, Stop, Muted})
    rehearsal(mode);
  puts("Dry fallback, invalid CRC, wrong bar, new worker, late reply, scene, "
       "rollover, detach, Stop, mute and Panic OK");
}
