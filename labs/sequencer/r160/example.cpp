// Reference performance. The large arrays stand in for external storage
// and observation only. The runtime never reads the observer.
#include "mm160.hpp"
#include "rack.hpp"
#include "score.hpp"
#include <algorithm>
#include <new>
#ifdef HOST
#include <cstdio>
#endif
#ifdef ARM
#define MEDIA __attribute__((section(".media")))
#else
#define MEDIA
#endif

namespace {
using mm160::Status;
using mm160::Stereo;
constexpr unsigned lap = 96000, pages = lap / 480, chunk = pages * 2048;
static_assert(sizeof(Stereo) == 4);
constexpr auto ok = Status::ok;
constexpr auto applied = mm159::Status::ok;
struct Archive {
  mm160::Manifest manifest;
  uint8_t score[studio::score_io::maxBytes];
  uint8_t media[2][chunk];
};
MEDIA Archive project;
MEDIA Stereo audio[4][lap];
unsigned pos = 0, events = 0;
uint32_t trace = 0;
int failure = 0;
#define CHECK(test)                                                                                    \
  do {                                                                                                 \
    if (!(test) && !failure) failure = __LINE__;                                                       \
  } while (0)

bool save(const void *in, unsigned n) {
  if (pos + n > sizeof(project.score)) return false;
  std::memcpy(project.score + pos, in, n);
  pos += n;
  return true;
}
bool load(void *out, unsigned n) {
  if (pos + n > sizeof(project.score)) return false;
  std::memcpy(out, project.score + pos, n);
  pos += n;
  return true;
}
bool read(void *, uint32_t id, uint32_t page, uint8_t *dst) {
  if (!id || id > 2 || page >= pages) return false;
  std::memcpy(dst, project.media[id - 1] + 2048 * page, 2048);
  return true;
}
bool write(void *, uint32_t id, uint32_t page, const uint8_t *src) {
  if (!id || id > 2 || page >= pages) return false;
  std::memcpy(project.media[id - 1] + 2048 * page, src, 2048);
  return true;
}
bool sync(void *, uint32_t id) {
  return id && id <= 2;
}

struct Player {
  mm159::Rack<4, 2> rack;
  mm160::Tape<2> tape{{nullptr, pages, read, write, sync}};
  mini::Sequencer song{{this, onMidi}};
  unsigned turn = 0, offset = 0;

  void renderTo(uint64_t end) {
    while (rack.frame() < end) {
      const auto dry = rack.tick();
      auto x = tape.tick({dry.left, dry.right});
      if (turn == 2) {
        const auto base = audio[0][offset];
        CHECK(x.l == base.l + dry.left && x.r == base.r + dry.right);
      }
      if (turn == 1 || turn == 3) CHECK(!dry.left && !dry.right);
      audio[turn][offset++] = x;
    }
  }
  static void onMidi(void *ctx, const mini::Output &o) {
    auto &p = *static_cast<Player *>(ctx);
    p.renderTo(o.frame);
    CHECK(p.rack.frame() == o.frame);
    // Example routing outside the engine. Channels have already been
    // consumed at ingress. No hidden controller identity survives.
    const uint8_t slot = o.track == 1 ? 10 : o.track == 2 ? 2 : 1;
    const auto m = o.midi;
    CHECK(!(m.status & 15) && m.source == 0);
    CHECK(p.rack.send({o.frame, slot, m.status, m.a, m.b}) == applied);
    for (auto x : {unsigned(o.frame), unsigned(slot), unsigned(m.status), unsigned(m.a), unsigned(m.b)})
      trace = (trace ^ x) * 16777619u;
    ++events;
#ifdef HOST
    printf("%llu,%u,%u,%u,%u\n", (unsigned long long)o.frame, slot, m.status, m.a, m.b);
#endif
  }
  void run(unsigned until, unsigned block) {
    while (offset < until && !failure) {
      unsigned count = std::min(until - offset, block);
      // One owner. Split at every event via the sink and fill the remainder.
      song.advance(count);
      renderTo(song.transport().frame);
      CHECK(tape.service(4) == ok);
    }
  }
  void next(unsigned index) {
    CHECK(offset == lap && tape.cursor() == 0 && !tape.pending() && tape.clipped() == 0);
    offset = 0;
    turn = index;
  }
  void silence() {
    song.stop();
    for (int t = 0; t < 3; t++)
      CHECK(song.clear({t, 0}));
    for (unsigned s : {1u, 2u, 10u})
      rack.disable(s);
    CHECK(!song.rows() && !song.voices() && !song.scheduled());
    CHECK(!rack.demand().pages && !rack.demand().voices);
  }
  void perform(unsigned block) {
    CHECK(song.tempo(120000));
    CHECK(rack.enable(10) == applied);
    CHECK(rack.load(2, mm159::Sound::Cascade) == mm159::Status::memory);
    CHECK(rack.applied(1) && rack.applied(10));
    CHECK(tape.record(1, lap + 1) == Status::length);
    CHECK(tape.record(1, lap) == ok);
    for (int step : {0, 3, 4, 7, 8, 10, 12, 14}) {
      int key = step == 4 || step == 12 ? 38 : step == 3 || step == 10 ? 42 : 36;
      CHECK(song.add({1, 0}, {step * mini::step, mini::step / 4, mini::Midi::note(key, 96)}));
    }
    song.play();
    CHECK(song.overdub(0));
    // Record one explicitly routed cable and monitor it exactly once.
    unsigned i = 0;
    for (int key : {50, 57, 60, 64, 62, 55}) {
      unsigned start = i * 14400 + (i % 2 ? 417 : 0);
      for (int velocity : {97, 0}) {
        run(start + (velocity ? 0 : 8000), block);
        auto m = mini::Midi::note(key, velocity);
        CHECK(song.input(mini::Input::Record, m));
        CHECK(song.input(mini::Input::Monitor, m));
      }
      i++;
    }
    song.endTake();
    run(lap, block);
    CHECK(song.rows() == 20 && song.passes() == 1 && events == 28);
    CHECK(studio::saveScore(song, save));
    silence();
    next(1);
    song.play();
    run(lap, block);
    CHECK(tape.take() == 1 && !std::memcmp(audio[0], audio[1], lap * 4));
    next(2);
    CHECK(rack.load(2, mm159::Sound::Cascade) == applied);
    CHECK(tape.overdub(2) == ok);
    unsigned step = 1;
    for (int key : {74, 72, 69, 67, 65, 69, 62}) {
      CHECK(song.add({2, 0}, {step * mini::step, mini::step, mini::Midi::note(key, 85)}));
      step += 2;
    }
    run(lap, block);
    CHECK(events == 42 && !song.stats().overflow && !song.stats().late);
    silence();
    next(3);
    run(lap, block);
    CHECK(!std::memcmp(audio[2], audio[3], lap * 4) && std::memcmp(audio[0], audio[2], lap * 4));
    CHECK(tape.take() == 2 && tape.previous() == 1 && tape.save(project.manifest) == ok);
    for (auto &a : audio)
      CHECK(!a[0].l && !a[0].r && !a[lap - 1].l && !a[lap - 1].r);
    tape.stop();
  }
  void reopen(unsigned block) {
    rack.disable(1);
    CHECK(studio::loadScore(song, load) && song.rows() == 20 && song.passes() == 1);
    CHECK(tape.restore(project.manifest) == ok);
    for (unsigned n : {3u, 1u}) {
      turn = n;
      offset = 0;
      CHECK(tape.play() == ok && tape.service(2) == ok);
      run(lap, block);
      tape.stop();
      if (n == 3) CHECK(tape.undo() == ok);
    }
    // Prove the saved MIDI take still performs on a fresh rack.
    CHECK(rack.enable(1) == applied && rack.enable(10) == applied);
    song.play();
    turn = 0;
    offset = 0;
    run(lap, block);
    CHECK(!std::memcmp(audio[0], audio[1], lap * 4));
    CHECK(song.undo({0, 0}) && song.rows() == 8);
    song.stop();
    CHECK(rack.send({rack.frame(), 1, 0x90, 60, 89}) == applied);
    CHECK(rack.demand().voices);
    // Panic is one rack action here. Do not route the optional external
    // 16-channel cleanup burst back through the neutral track map.
    song.attach({});
    song.panic();
    rack.panic();
    for (int i = 0; i < 256; i++) {
      auto x = rack.tick();
      CHECK(!x.left && !x.right);
    }
  }
};
alignas(Player) uint8_t room[sizeof(Player)];
} // namespace

extern "C" {
uint8_t *archive() {
  return reinterpret_cast<uint8_t *>(&project);
}
unsigned archiveBytes() {
  return sizeof project;
}
Stereo *pcm() {
  return audio[0];
}
unsigned eventTrace() {
  return trace;
}
unsigned footprint() {
  return sizeof(Player);
}
int start(unsigned block, unsigned reload) {
  if (!block || block > 480) return -1;
  pos = events = failure = 0;
  trace = 2166136261u;
  auto p = new (room) Player;
  if (reload)
    p->reopen(block);
  else
    p->perform(block);
  p->~Player();
  return failure;
}
}

#ifdef HOST
int main(int argc, char **argv) {
  if (argc != 4) return 2;
  bool reload = argv[1][0] == 'r';
  auto file = std::fopen(argv[2], reload ? "rb" : "wb");
  if (!file) return 3;
  if (reload &&
      (std::fread(archive(), 1, archiveBytes(), file) != archiveBytes() || std::fgetc(file) != EOF))
    return 4;
  int rc = start(reload ? 127 : 48, reload);
  fprintf(stderr, "run=%s error_line=%d bytes=%u score=%u events=%u trace=%08x\n", argv[1], rc,
          footprint(), pos, events, trace);
  if (rc) return 5;
  if (!reload && std::fwrite(archive(), 1, archiveBytes(), file) != archiveBytes()) return 6;
  if (std::fclose(file)) return 7;
  auto out = std::fopen(argv[3], "wb");
  if (!out || std::fwrite(pcm(), 1, sizeof audio, out) != sizeof audio || std::fclose(out)) return 8;
}
#endif
