// One serialized player. No scheduler in the supervisor or on the display.
#include "linux_hat.hpp"
#include "player.hpp"
#include <cstdio>
#include <new>
using namespace mm164;
namespace {
constexpr unsigned cap = 4 * 1024 * 1024, pages = 800;
struct Work {
  uint32_t id{};
  Byte data[pages][2048];
} work[3];
bool readPage(void *, uint32_t id, uint32_t index, Byte *dst) {
  for (auto &w : work)
    if (id && id == w.id && index < pages) {
      memcpy(dst, w.data[index], 2048);
      return true;
    }
  return false;
}
bool writePage(void *, uint32_t id, uint32_t index, const Byte *src) {
  for (auto &w : work)
    if (id && id == w.id && index < pages) {
      memcpy(w.data[index], src, 2048);
      return true;
    }
  return false;
}
// Optional digital comparison at the common event boundary. Never enabled by
// the service.
bool trace;
Byte events[64][12];
unsigned count;
void observe(void *, Byte slot, const Event &e) {
  if (count >= 64)
    std::abort();
  auto row = events[count++];
  memcpy(row, &e.time, 8);
  row[8] = slot;
  row[9] = e.status;
  row[10] = e.a;
  row[11] = e.b;
}
struct Bank {
  Byte image[cap];
  alignas(Player) Byte state[sizeof(Player)];
  Player *p{};
  Ticket ports[6]{};
  void fresh() {
    if (p)
      p->~Player();
    p = new (state) Player({nullptr,
                            trace ? observe : nullptr,
                            nullptr,
                            {nullptr, pages, readPage, writePage,
                             [](void *, uint32_t) { return true; }}});
    for (auto &port : ports)
      port = {};
  }
} bank[2];
int active;
Player &livePlayer() { return *bank[active].p; }
hat::Panel<hat::Linux> panel;
unsigned lane = 2;
hat::State state() {
  auto &p = livePlayer();
  auto h = mm160::position(p.song, lane);
  hat::State s;
  s.sound = p.enabled;
  s.panic = p.graph.muted();
  s.running = h.playing;
  s.step = h.step;
  s.steps = h.steps;
  s.lane = lane;
  s.clip = h.slot >= 0 && h.slot < 5 ? h.slot : 0;
  s.bpm = p.set.song.tempo;
  const auto &patch = p.graph.patch();
  s.enabled = patch.enabled;
  const auto &input = patch.port[patch.find(Keys)].in;
  for (unsigned i = 0; i < 16; ++i)
    s.routes[i] = input.cables[i];
  for (unsigned i = 0; i < 32; ++i)
    if (p.set.song.clip[lane][s.clip].steps[i].vel)
      s.hits |= 1u << i;
  if (p.error)
    snprintf(s.message, sizeof s.message, "%s", p.error);
  return s;
}
unsigned heldMask;
bool dubAtWrap;
unsigned sourceIDs[2];
bool action(void *, hat::Action e) {
  auto &p = livePlayer();
  switch (e.kind) {
  case hat::Sound:
    if (e.a && p.graph.muted() && !p.resume())
      return false;
    p.enabled = e.a;
    return true;
  case hat::Transport:
    if (p.graph.muted())
      return false;
    if (e.a)
      p.song.play();
    else
      p.song.stop();
    return true;
  case hat::Panic:
    p.enabled = false;
    p.panic();
    heldMask = 0;
    dubAtWrap = false;
    return true;
  case hat::Midi: {
    bool on = (e.a & 240) == 144;
    if (on)
      heldMask = state().routes[e.a & 15] & p.graph.patch().enabled;
    for (unsigned i = 1; i <= 16; i++)
      if (heldMask & bit(i))
        p.play(i, e.a & 240, e.b, e.c);
    if (!on)
      heldMask = 0;
    return true;
  }
  case hat::EditEnd:
    return true; // committed once on the debounced attack
  case hat::EditBegin: {
    if (p.graph.muted() || !p.heads() || p.set.recording || e.a >= 8 ||
        e.b >= 5 || e.c >= 32)
      return false;
    auto &s = p.set;
    auto old = static_cast<const apc::State &>(s);
    auto &note = s.song.clip[e.a][e.b].steps[e.c];
    if (note.vel)
      note.vel = 0;
    else {
      note.key = e.a ? 60 : 36;
      note.vel = 96;
    }
    p.error = s.apply(s.context, p.frame(), old, s);
    if (p.error)
      static_cast<apc::State &>(s) = old;
    return p.good();
  }
  }
  return false;
}
hat::Surface surface(Rate, action, nullptr);
unsigned generation;
bool load(unsigned n, bool validateOnly) {
  auto &next = bank[1 - active];
  next.fresh();
  if (n && !next.p->open(mm161::Source::bytes(next.image, n))) {
    printf("error %s\n", next.p->error ? next.p->error : "invalid image");
    return false;
  }
  if (next.p->graph.patch().find(Keys) == r158::none || !next.p->heads()) {
    puts("error project layout");
    return false;
  }
  if (validateOnly)
    return true;
  auto &old = bank[active];
  for (unsigned i = 0; i < 6; i++)
    if (old.ports[i].generation &&
        next.p->attach(i + 101, next.ports[i], r158::Path::OS) != Code::Ok) {
      puts("error attachment");
      return false;
    }
  surface.lost(old.p->frame());
  old.p->panic();
  surface = hat::Surface(Rate, action, nullptr);
  for (auto &w : work)
    w.id = 0;
  active = 1 - active;
  dubAtWrap = false;
  sourceIDs[0] = next.p->tape.take();
  sourceIDs[1] = next.p->tape.previous();
  generation = next.p->project.version();
  return true;
}
bool tape(bool dub, unsigned frames) {
  auto &p = livePlayer();
  auto &t = p.tape;
  if (t.pending() || p.graph.muted())
    return false;
  static uint32_t next = 0;
  for (auto &w : work)
    if (!w.id || (w.id != t.take() && w.id != t.previous())) {
      // Skip both immutable IDs, even when undo has swapped them.
      while (!++next || next == t.take() || next == t.previous() ||
             next == sourceIDs[0] || next == sourceIDs[1]) {
      }
      w.id = next;
      return (dub ? t.overdub(next) : t.record(next, frames)) ==
             mm160::Status::ok;
    }
  return false;
}
void command(const char *line) {
  auto &p = livePlayer();
  char cmd[24]{};
  unsigned a = 0, b = 0, c = 0, d = 0;
  int argc = sscanf(line, "%23s %u %u %u %u", cmd, &a, &b, &c, &d) - 1;
  auto is = [&](const char *key, int n = 0) {
    return argc == n && !strcmp(key, cmd);
  };
  if (trace && is("trace")) {
    printf("ok %u\n", count * 12);
    fwrite(events, 12, count, stdout);
    return;
  }
  if (is("status")) {
    auto s = state();
    printf("frame=%llu generation=%u enabled=%u slots=%u panic=%u running=%u "
           "step=%u first=%u hits=%u rows=%d held=%u take=%u previous=%u "
           "hat=%d rejected=%u queued_dub=%u\n",
           (unsigned long long)p.frame(), generation, p.enabled, s.enabled,
           s.panic, s.running, s.step + 1, surface.screen(s).first + 1, s.hits,
           p.song.rows(), p.graph.held(), p.tape.take(), p.tape.previous(),
           int(panel.state), p.rejected, dubAtWrap);
    return;
  }
  if (is("render", 1) && a && a <= 2048) {
    short pcm[4096];
    if (panel.state == hat::Result::Ready)
      panel.tick(surface, p.frame(), uint32_t(p.frame() / 48), state());
    unsigned pre = 0;
    bool ok = true;
    if (!p.tape.active())
      dubAtWrap = false;
    if (dubAtWrap && p.tape.frames() - p.tape.cursor() <= a) {
      pre = p.tape.frames() - p.tape.cursor();
      dubAtWrap = false;
      ok = p.render(pcm, pre) && tape(true, 0);
    }
    if (a > pre)
      ok = p.render(pcm + 2 * pre, a - pre) && ok;
    printf("%u %u %u\n", p.enabled, p.graph.muted(), ok);
    fwrite(pcm, 4, a, stdout);
    return;
  }
  if (is("lights", 1) && a < 2) {
    apc::Feedback f{};
    if (p.feedback(a, f)) {
      printf("ok %zu\n", sizeof f);
      fwrite(&f, 1, sizeof f, stdout);
    } else
      puts("error no view");
    return;
  }
  if ((is("load", 1) || is("verify", 1)) && a <= cap) {
    if (fread(bank[1 - active].image, 1, a, stdin) != a)
      std::abort();
    if (load(a, is("verify", 1)))
      puts("ok");
    return;
  }
  p.clearError();
  if (is("save")) {
    auto dst = bank[1 - active].image;
    auto n = p.save(mm161::Sink::bytes(dst, cap), generation + 1);
    if (n) {
      ++generation;
      printf("ok %u\n", n);
      fwrite(dst, 1, n, stdout);
      return;
    }
    printf("error %s\n", p.error ? p.error : "save failed");
    return;
  }
  bool ok = false;
  Code code = Code::Ok;
  if (is("enable") && !p.graph.muted())
    ok = p.enabled = true;
  else if (is("mute")) {
    p.enabled = false;
    ok = true;
  } else if (is("panic"))
    ok = action(nullptr, {p.frame(), hat::Panic});
  else if (is("resume"))
    ok = p.resume();
  else if (is("play") || is("stop"))
    ok = action(nullptr, {p.frame(), hat::Transport, Byte(is("play"))});
  else if (is("seek", 1) && a >= 1 && a <= 32)
    ok = bool(p.song.seek((a - 1) * mini::step));
  else if (is("arm", 1) && a < 8 && !p.graph.muted())
    ok = bool(p.song.overdub(a));
  else if (is("end")) {
    p.song.endTake();
    ok = true;
  } else if (is("print", 1) && a && a <= pages * 480)
    ok = tape(false, a);
  else if (is("dub") && !dubAtWrap && p.tape.active() && !p.tape.pending())
    ok = p.tape.cursor() ? (dubAtWrap = true) : tape(true, 0);
  else if (is("loop") && !p.graph.muted())
    ok = p.tape.play() == mm160::Status::ok;
  else if (is("unloop")) {
    dubAtWrap = false;
    p.tape.stop();
    ok = true;
  } else if (is("undo"))
    ok = p.tape.undo() == mm160::Status::ok;
  else if (is("streams", 1) && a < 4)
    ok = p.streams(a);
  else if (is("lane", 1) && a < 8) {
    lane = a;
    ok = true;
  } else if (is("sample", 1) && a <= 255)
    ok = surface.sample(p.frame(), a, state());
  else if (is("route", 2) && a >= 1 && a <= 16 && b <= 65535) {
    auto patch = p.graph.patch();
    patch.port[patch.find(Keys)].in.cables[a - 1] = b;
    code = p.graph.apply(patch);
    ok = code == Code::Ok;
  } else if (a >= 101 && a <= 106) {
    auto &t = bank[active].ports[a - 101];
    if (is("attach", 1) && !t.generation)
      code = p.attach(a, t, r158::Path::OS);
    else if (is("detach", 1) && t.generation) {
      code = p.detach(t);
      if (code == Code::Ok)
        t = {};
    } else if (is("midi", 4) && t.generation && b >= 128 && b <= 255 &&
               c < 128 && d < 128)
      code = p.receive(t, b, c, d);
    else
      code = Code::Invalid;
    ok = code == Code::Ok;
  } else if (a >= 1 && a <= 16) {
    if (is("activate", 1))
      ok = p.activate(a) == Status::ok;
    if (is("disable", 1))
      ok = p.disable(a) == Status::ok;
    if (is("voices", 3) && b <= Voices && c <= Voices)
      ok = p.configure(a, b, c) == Status::ok;
    if ((is("program", 2) || is("single", 2)) && b < 7)
      ok = p.program(a, Sound(b), is("single", 2)) == Status::ok;
    if (is("local", 4) && (b == 128 || b == 144) && c < 128 && d < 128 &&
        !p.graph.muted())
      ok = p.play(a, b, c, d);
    if (is("note", 3) && b < 128 && c < 128 && !p.graph.muted())
      ok = p.play(a, c ? 144 : 128, b, c);
  }
  if (ok && p.good())
    puts("ok");
  else
    printf("error %s\n", p.error            ? p.error
                         : code != Code::Ok ? r158::reason(code)
                                            : "refused");
}
} // namespace
int main(int argc, char **argv) {
  trace = argc == 2 && !strcmp(argv[1], "--trace");
  bank[0].fresh();
  if (argc == 2 && !strcmp(argv[1], "--hat"))
    panel.start(hat::Mode::LinuxStock);
  char line[256];
  while (fgets(line, sizeof line, stdin)) {
    command(line);
    fflush(stdout);
  }
  panel.stop(surface, livePlayer().frame());
  livePlayer().panic();
}
