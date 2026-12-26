#include "live.inc"
using namespace sim;
void sweep() {
  assert(crossing::install(true, {&medium, 5969788, Medium::readGM}));
  assert(crossing::install(false, {&medium, 9984288, Medium::readPocket}));
  for (unsigned i = 0; i < 5; i++) {
    auto &p = fresh();
    if (!p.open(medium.song(i))) {
      fprintf(stderr, "song %u %s\n", i, p.error);
      abort();
    }
    assert(!p.enabled && !p.song.transport().playing);
  }
  auto &p = fresh();
  assert(p.open(medium.song(0)));
  p.enabled = true;
  auto start = disk.reads;
  for (int i = 0; i < 144; i++) {
    auto patch =
        i < 136 ? *mm159::stock(Sound::Tines) : mm159::instrument(i - 136);
    if (i < 136) {
      memcpy(patch.voice.literal[0], "TGM", 3);
      patch.voice.literal[0][3] = i;
    }
    assert(p.activate(1, &patch) == Status::ok);
    int key = i >= 128 && i < 136 ? 36 : 60;
    assert(p.play(1, 144, key, 110) && p.render(pcm, 4096) && signal(0, 4096));
    p.panic();
    assert(p.resume());
  }
  assert(!crossing::fault);
  printf("5 songs, 136 GM and 8 Pocket tones, %u read calls\n",
         disk.reads - start);
  for (unsigned i = 0; i < 72; i++) {
    short v;
    assert(medium.pocket(i, 0, v) &&
           medium.pocket(i, medium.frames(i) - 1, v) &&
           !medium.pocket(i, medium.frames(i), v));
  }
  for (int i = 0; i < 2; i++) {
    auto data = file(i ? "Pocket.pcm" : "TimGM6mb.sf2");
    B chunk[1537];
    for (unsigned off = 0; off < data.size();) {
      unsigned n = std::min<unsigned>(sizeof chunk, data.size() - off);
      assert(medium.asset(i, off, n, chunk) &&
             !memcmp(chunk, data.data() + off, n));
      off += n;
    }
  }
}
void errors() {
  auto prior = medium.current();
  auto sink = medium.begin();
  disk.fail = disk.writes + 2;
  assert(!sink.write(sink.ctx, 0, saved, used) && !medium.commit(used));
  restart();
  assert(!prior.live() && medium.current().size == used);
  sink = medium.begin();
  assert(sink.write(sink.ctx, 0, saved, used));
  disk.flushFail = true;
  assert(!medium.commit(used));
  disk.flushFail = false;
  restart();
  assert(medium.current().size == used);
  sink = medium.begin();
  assert(sink.write(sink.ctx, 0, saved, used) && medium.commit(used));
  disk.bytes[Medium::slot(medium.latest) + 1500] ^= 1;
  restart();
  assert(medium.degraded && medium.current().size == used &&
         medium.generation == 1);
  disk.unplug = true;
  short v;
  assert(!medium.gm(0, v));
  disk.unplug = false;
  restart();
  disk.bytes[4096] ^= 1;
  assert(!medium.gm(0, v));
  disk.bytes[4096] ^= 1;
  restart();
  auto &p = fresh();
  assert(p.open(medium.song(0)));
  assert(p.tape.record(42, 48000) == mm160::Status::ok);
  disk.fail = disk.writes + 1;
  p.enabled = true;
  p.render(pcm, 960);
  assert(!p.tape.take() && medium.fault);
  restart();
  assert(medium.current().size == used);
  puts("torn save, flush failure, corrupt latest, stale session, lost media, "
       "sample CRC, failed tape write recovered");
}
int main(int argc, char **argv) {
  assert(argc == 3);
  for (bool banks : {false, true})
    for (auto b : {&sd, &usb}) {
      device = b;
      disk.bytes = file(argv[1]);
      restart();
      if (banks)
        sweep();
      restart();
      unsigned before = disk.us;
      if (start(medium.current().size, 48))
        return 1;
      for (auto name : {"events.bin", "take.pcm", "After.mmp"}) {
        auto expected =
            file((std::string(banks ? "bank-" : "") + name).c_str());
        const void *actual = *name == 'e'   ? (void *)events
                             : *name == 't' ? (void *)pcm
                                            : (void *)saved;
        unsigned n = *name == 'e'   ? count * 12
                     : *name == 't' ? sizeof pcm
                                    : used;
        assert(expected.size() == n && !memcmp(expected.data(), actual, n));
      }
      printf("%s %s six checks exact %u events 400000 frames %u saved bytes, "
             "simulated slow USB cost %u ms\n",
             banks ? "Pocket" : "factory", b == &sd ? "SD" : "MSC", count, used,
             (disk.us - before) / 1000);
      errors();
      if (!banks)
        continue;
      auto &q = fresh();
      assert(q.open(medium.current()) && !q.enabled);
      assert(q.program(1, Sound::Hybrid) == Status::ok);
      unsigned len = q.save(medium.begin(), 4);
      assert(medium.commit(len));
      restart();
      assert(medium.current().read(0, returned, len));
      store("Return.mmp", returned, len);
      auto incoming = file(argv[2]);
      auto sink = medium.begin();
      assert(sink.write(sink.ctx, 0, incoming.data(), incoming.size()) &&
             medium.commit(incoming.size()));
      restart();
      auto &z = fresh();
      assert(z.open(medium.current()) && !z.enabled);
      auto patch = mm159::instrument(0);
      memcpy(patch.voice.literal[0], "TGM", 3);
      patch.voice.literal[0][3] = 41;
      assert(z.activate(1, &patch) == Status::ok);
      len = z.save(medium.begin(), z.project.version() + 1);
      assert(medium.commit(len));
      restart();
      assert(medium.current().read(0, returned, len));
      store("ChainBack.mmp", returned, len);
      liveTest(argv[1]);
    }
  printf("Medium %zu Blocks %zu Player %zu\n", sizeof medium, sizeof sd,
         sizeof(Player));
}
