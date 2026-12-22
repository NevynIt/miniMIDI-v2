#include "player.hpp"
#include <cstring>
#include <new>
#ifdef HOST
#include <cstdio>
#include <cstdlib>
#endif
using namespace mm164;
namespace {
enum Action {
  Start,
  Enable,
  Note,
  Connect,
  Load,
  Raw,
  Patch,
  Follow,
  Paint,
  Edit,
  Jump,
  Browse,
  Record,
  End,
  Print,
  StopScore,
  Free,
  Dub,
  Loop,
  Recover,
  Refuse,
  Unplug,
  Retry,
  Panic,
  Resume,
  Exchange
};
struct Step {
  unsigned at;
  Action action;
  unsigned a = 0, b = 0, c = 0, d = 0;
};
constexpr Step steps[] = {
#define X(...) {__VA_ARGS__},
#include "actions.inc"
#undef X
};
constexpr unsigned frames = 304000, cap = 600000;
#ifdef ARM
#define MEDIA __attribute__((section(".media")))
#else
#define MEDIA
#endif
// Test adapter only. Backing storage and observations are external to the player.
Byte boot[1100];
MEDIA Byte image[cap], saved[cap], returned[cap], pages[2][100][2048];
MEDIA short pcm[(frames + 96000) * 2];
MEDIA Byte events[4096][12];
unsigned count, used, now, peak, failure;
unsigned checkpoints[8];
alignas(Player) Byte workspace[sizeof(Player)];
Player *current;
Ticket ticket[6];
Ticket old;
apc::Feedback x, y;

bool invalid;
void observe(void *, Byte slot, const Event &e) {
  if (count >= 4096) {
    invalid = true;
    return;
  }
  auto d = events[count++];
  memcpy(d, &e.time, 8);
  d[8] = slot;
  d[9] = e.status;
  d[10] = e.a;
  d[11] = e.b;
}
bool read(void *, uint32_t id, uint32_t k, Byte *b) {
  if (id < 1 || id > 2 || k >= 100)
    return false;
  memcpy(b, pages[id - 1][k], 2048);
  return true;
}
bool write(void *, uint32_t id, uint32_t k, const Byte *b) {
  if (id < 1 || id > 2 || k >= 100)
    return false;
  memcpy(pages[id - 1][k], b, 2048);
  return true;
}
Player &fresh() {
  if (current)
    current->~Player();
  memset(workspace, 0, sizeof workspace);
  current = new (workspace)
      Player({nullptr, observe, nullptr, {nullptr, 100, read, write, [](void *, uint32_t) {
                                            return true;
                                          }}});
  return *current;
}
bool signal(unsigned a, unsigned b) {
  for (unsigned i = a * 2; i < b * 2; i++)
    if (pcm[i])
      return true;
  return false;
}
bool same(unsigned a, unsigned b) { return !memcmp(pcm + 2 * a, pcm + 2 * b, 48000 * 4); }
bool check(bool good, int line) {
  if (!good) {
    failure = line;
#ifdef HOST
    fprintf(stderr, "failure line %d at %u frame %llu event %u error %s\n", line, now,
            (unsigned long long)current->frame(), count, current->error ? current->error : "none");
#endif
  }
  return good;
}
#define TEST(...)                                                                                  \
  if (!check(bool(__VA_ARGS__), __LINE__))                                                         \
  return failure
using Tape = mm160::Status;
unsigned run(unsigned bytes, unsigned chunk) {
  count = used = failure = now = peak = 0;
  invalid = false;
  for (auto &t : ticket)
    t = {};
  auto &p = fresh();
  TEST(bytes <= cap && chunk && p.good());
  TEST(p.open(mm161::Source::bytes(image, bytes)));
  auto send = [&](unsigned role, Byte st, Byte a, Byte b) {
    return role >= 101 && role <= 106 && p.receive(ticket[role - 101], st, a, b) == Code::Ok;
  };
  auto tap = [&](unsigned role, Byte n) {
    return send(role, 144, n, 127) && send(role, 128, n, 0);
  };
  auto page = [&](unsigned role, int k) { return tap(role, 98) && tap(role, live::coord(k)); };
  unsigned baseline = 0;
  for (auto action : steps) {
    auto [t, op, i, j, k, l] = action;
    now = t;
    TEST(t <= frames && p.frame() <= t);
    while (p.frame() < t) {
      auto n = std::min(chunk, t - unsigned(p.frame()));
      TEST(p.render(pcm + 2 * p.frame(), n));
      TEST(p.frame() == p.song.transport().frame);
    }
    TEST(!invalid && !p.song.stats().overflow && p.good());
    switch (op) {
    case Start:
      TEST(mm161::useAtBoot(mm161::Sink::bytes(boot, sizeof boot), 1, "Crossing.mmp", p.project));
      TEST(!p.enabled && !p.song.transport().playing && p.song.transport().recorder < 0 &&
           !p.tape.active());
      TEST(p.graph.patch().enabled == 1 && p.rack.demand().pages == 1);
      TEST(p.graph.view(Keys).state == Code::Absent && p.graph.view(Main).state == Code::Ok);
      break;
    case Enable:
      TEST(!signal(0, 48));
      p.enabled = true;
      break;
    case Note:
      TEST(p.play(i, j, k, l));
      break;
    case Load:
      TEST(p.activate(i) == Status::ok);
      break;
    case Raw:
      TEST(send(i, j, k, l));
      break;
    case Connect: {
      TEST(signal(48, t) && count == 2);
      auto main = p.graph.view(Main).ticket;
      for (unsigned id = 101; id <= 106; id++) {
        TEST(p.attach(id, ticket[id - 101]) == Code::Ok);
      }
      Ticket other{};
      TEST(p.attach(Keys, other) == Code::Conflict);
      TEST(main.generation == p.graph.view(Main).ticket.generation);
      TEST(p.graph.view(AKeys).ticket.generation != p.graph.view(APanel).ticket.generation);
      TEST(p.piano.profile().pedals == 0 && p.piano.profile().lights);
      checkpoints[0] = count;
      break;
    }
    case Patch: {
      TEST(count == 10 && events[2][8] == 1 && events[3][8] == 10 && events[4][8] == 2 &&
           events[5][8] == 1);
      TEST(events[2][9] == 144 && events[3][9] == 144 && p.piano.sounding() == 0);
      TEST(page(APanel, 12) && tap(APanel, live::coord(9)));
      TEST(p.selection(0) == 10 && p.selection(1) == 1 && p.feedback(0, x));
      TEST(x.lamps[9][3] == 21 && x.lamps[15][3] == 41);
      TEST(tap(APanel, 0) && p.a.panel.page == live::MIDI);
      TEST(p.feedback(0, x) && x.keys[1] && x.keys[2] && !x.keys[3]);
      TEST(page(BPanel, live::Device) && tap(BPanel, live::coord(8 + 2)));
      TEST(p.set.song.strip[2].program == 2 &&
           p.rack.applied(1)->voice.kind == mm159::stock(Sound::Brass)->voice.kind);
      TEST(p.a.panel.page == live::MIDI && p.b.panel.page == live::Device);
      TEST(p.feedback(0, x) && p.feedback(1, y) && x.keys[1] && !y.keys[1] && y.keys[2]);
      checkpoints[1] = count;
      break;
    }
    case Follow:
      TEST(events[10][8] == 2 && events[10][11] == 44 && events[11][8] == 1 &&
           events[11][11] == 64);
      TEST(page(APanel, live::Steps) && page(BPanel, live::Detail) && tap(APanel, 6));
      TEST(p.a.panel.visibleBeat() == 6 && p.a.panel.t == 2);
      TEST(tap(APanel, 91) && p.song.transport().playing);
      break;
    case Paint: {
      auto pos = mm160::position(p.song, 2);
      TEST(pos.playing && pos.step + 1 == i && pos.window(4, 24) == 4 * pos.beat &&
           pos.window(32, 24) == 0);
      TEST(p.feedback(0, x) && p.feedback(1, y));
      TEST(p.a.panel.visibleBeat() == int(pos.beat) && p.a.panel.page == live::Steps &&
           p.a.panel.t == 2);
      TEST(x.lamps[32 + pos.beat][3] == 3 && x.lamps[(pos.step % 4) * 8 + 2][3] == 3);
      TEST(p.b.panel.page == live::Detail && p.b.panel.stepTarget(8).index == 0 &&
           y.lamps[8 + pos.step][3] == 3);
      checkpoints[2] = checkpoints[2] * 37 + i;
      break;
    }
    case Edit:
      TEST(p.a.panel.stepTarget(26).index == 7 && p.a.panel.editTarget(26).index == 3);
      TEST(send(AKeys, 144, i, 117) && send(APanel, 128, 10, 0) && send(AKeys, 128, i, 0));
      TEST(p.set.song.clip[2][0].steps[3].key == i && !p.set.song.clip[2][0].steps[7].vel);
      break;
    case Jump:
      TEST(p.song.seek(mini::step * (i - 1)));
      break;
    case Browse:
      TEST(p.set.song.clip[2][0].steps[7].vel == 96 && !p.set.song.clip[2][0].steps[8].vel);
      TEST(p.song.rows() == 6 && tap(APanel, 81) && tap(APanel, 5));
      TEST(p.heads() && !p.set.playing && p.a.panel.visibleBeat() == 5);
      break;
    case Record:
      p.song.play();
      TEST(p.song.overdub(2));
      break;
    case End:
      p.song.endTake();
      p.song.stop();
      TEST(p.song.rows() == 9);
      break;
    case Print:
      TEST(p.streams(3) && p.tape.record(1, 48000) == Tape::ok);
      p.song.play();
      baseline = count;
      break;
    case StopScore:
      p.song.stop();
      break;
    case Free: {
      TEST(p.sample[1].reads > 2 && !p.sample[1].underruns && p.sample[0].reads > 0);
      TEST(!p.tape.cursor() && p.tape.take() == 1 && !p.tape.pending() && !p.tape.clipped());
      unsigned literal = 0;
      for (unsigned ix = baseline; ix < count; ++ix) {
        unsigned long long at;
        memcpy(&at, events[ix], 8);
        if (events[ix][8] != 1)
          continue;
        if (at == 96117 && events[ix][9] == 144 && events[ix][11] == 83)
          literal |= 1;
        if (at == 97713 && events[ix][9] == 176 && events[ix][10] == 74)
          literal |= 2;
        if (at == 99622 && events[ix][9] == 128 && events[ix][11] == 39)
          literal |= 4;
      }
      TEST(literal == 7);
      p.song.stop();
      TEST(p.streams(0));
      for (auto s : {1, 2, 10}) {
        TEST(p.disable(s) == Status::ok);
      }
      TEST(!p.rack.demand().voices && !p.graph.patch().enabled);
      break;
    }
    case Dub:
      TEST(same(96000, 144000) && signal(144000, 192000));
      TEST(p.program(3, Sound::Velvet) == Status::ok && p.tape.overdub(2) == Tape::ok);
      break;
    case Loop:
      TEST(p.tape.take() == 2 && p.tape.previous() == 1 && !p.tape.cursor() && !p.tape.clipped());
      TEST(p.disable(3) == Status::ok);
      break;
    case Recover:
      TEST(same(192000, 240000) && !same(96000, 240000));
      p.tape.stop();
      checkpoints[3] = count;
      for (auto s : {1, 2, 10}) {
        TEST(p.activate(s) == Status::ok);
      }
      break;
    case Refuse: {
      TEST(signal(288010, t));
      const auto *live = p.rack.applied(1);
      TEST(p.activate(3) == Status::memory && p.error && live == p.rack.applied(1) &&
           p.rack.demand().voices);
      p.clearError();
      break;
    }
    case Unplug:
      old = ticket[0];
      TEST(p.detach(old) == Code::Ok && !p.graph.held() && p.graph.stats().releases == 1);
      TEST(p.receive(old, 144, 60, 96) == Code::Stale);
      break;
    case Retry:
      TEST(!p.rack.demand().voices && p.disable(2) == Status::ok && p.activate(3) == Status::ok);
      ticket[0] = {};
      TEST(p.attach(Keys, ticket[0]) == Code::Ok && old.generation != ticket[0].generation);
      break;
    case Panic:
      TEST(signal(294004, t));
      p.panic();
      break;
    case Resume:
      TEST(!signal(295017, t) && !p.rack.demand().voices && !p.graph.held() && p.resume());
      break;
    case Exchange:
      TEST(signal(296033, t) && !p.rack.demand().voices);
      TEST(p.rejected == 1 && p.good() && !p.graph.stats().xruns);
      checkpoints[4] = count;
      TEST(p.streams(3));
      used = p.save(mm161::Sink::bytes(saved, cap), 3);
      TEST(used);
      break;
    }
  }
  // Repackage without the long sample, preserving a valid directory and all other sections.
  {
    mm161::Project data, choice;
    TEST(data.open(saved, used) == mm161::Status::ok);
    mm161::Builder missing(returned, cap, 4);
    for (unsigned i = 0; i < data.count(); i++) {
      auto name = data.at(i)->name;
      if (strcmp(name, "Dusk.wav")) {
        TEST(missing.copy(data, name));
      }
    }
    auto n = missing.finish();
    TEST(n);
    auto &candidate = fresh();
    TEST(!candidate.open(mm161::Source::bytes(returned, n)) && candidate.error &&
         !strcmp(candidate.error, "Dusk.wav"));
    char bootName[36];
    TEST(choice.open(mm161::Source::bytes(boot, sizeof boot), true) == mm161::Status::ok);
    TEST(mm161::bootName(choice, bootName) && !strcmp(bootName, "Crossing.mmp"));
  }
  auto &q = fresh();
  TEST(q.open(mm161::Source::bytes(saved, used)) && !q.enabled && !q.tape.active());
  TEST(!q.song.transport().playing && q.song.transport().recorder < 0 && q.song.rows() == 9);
  TEST(q.set.song.strip[2].program == 2 && q.tape.take() == 2 && q.project.find("liner.txt"));
  TEST(q.graph.patch().enabled == (bit(1) | bit(3) | bit(10) | bit(15) | bit(16)));
  TEST(q.piano.profile().pedals == 0 && q.piano.profile().saved == 1);
  q.enabled = true;
  for (unsigned i = 0; i < 2; ++i) {
    if (i) {
      TEST(q.tape.undo() == Tape::ok);
    }
    TEST(q.tape.play() == Tape::ok);
    TEST(q.render(pcm + 2 * (frames + i * 48000), 48000));
    TEST(same(frames + i * 48000, i ? 96000 : 192000));
    q.tape.stop();
  }
  checkpoints[5] = q.song.rows();
  for (auto s : pcm)
    peak = std::max(peak, unsigned(std::abs(int(s))));
  TEST(peak && peak < 32767);
  return 0;
}
} // namespace
extern "C" {
unsigned start(unsigned n, unsigned chunk) {
  memset(checkpoints, 0, sizeof checkpoints);
  return run(n, chunk);
}
unsigned footprint() { return sizeof(Player); }
Byte *input() { return image; }
Byte *output() { return saved; }
Byte *result() { return returned; }
unsigned sizeOut() { return used; }
short *audio() { return pcm; }
Byte *trace() { return &events[0][0]; }
unsigned rows() { return count; }
unsigned maximum() { return peak; }
unsigned *checks() { return checkpoints; }
// Load a different build's actual output. Stage a patch edit, keep all media.
unsigned change(unsigned n) {
  auto &q = fresh();
  if (n > cap || !q.open(mm161::Source::bytes(image, n)) || q.tape.take() != 2 || q.enabled ||
      q.song.transport().playing || q.song.rows() != 9 || q.program(1, Sound::Hybrid) != Status::ok)
    return 0;
  return q.save(mm161::Sink::bytes(returned, cap), q.project.version() + 1);
}
}
#ifdef HOST
void store(const char *name, const void *p, unsigned n) {
  auto f = fopen(name, "wb");
  if (!f || fwrite(p, 1, n, f) != n || fclose(f))
    abort();
}
int main(int argc, char **argv) {
  if (argc < 2)
    return 1;
  auto f = fopen(argv[1], "rb");
  if (!f)
    return 1;
  unsigned n = fread(image, 1, cap, f);
  if (!feof(f) || fclose(f))
    return 1;
  if (argc == 2) {
    auto &q = fresh();
    TEST(q.open(mm161::Source::bytes(image, n)) && q.project.version() == 4 &&
         q.set.song.strip[2].program == 6);
    TEST(q.tape.take() == 2 && !q.tape.active() && q.song.rows() == 9 && !q.enabled);
    puts("generation 4 Hybrid, stopped, 9 events, take 2 and parent recovered");
    return 0;
  }
  if (start(n, atoi(argv[2])))
    return 1;
  store("After.mmp", saved, used);
  store("take.pcm", pcm, sizeof pcm);
  store("events.bin", events, count * 12);
  printf("Player %zu bytes, %u events, peak %u, %u project bytes, checkpoints", sizeof(Player),
         count, peak, used);
  for (auto v : checkpoints)
    printf(" %u", v);
  puts("");
}
#endif
