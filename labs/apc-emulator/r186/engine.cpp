// Include the pinned control translation unit once. HAT edits need its active
// deck.
#include "control.cpp"
#include "lcd_link.hpp"
#include "gpio.hpp"
#include <cstdio>
namespace {
constexpr unsigned cap = 32u << 20;
Player &livePlayer() { return deck->p; }
lcd::Buttons buttons;
int panelStatus;
unsigned lane = 2;
bool wantScreen;
unsigned retry;
bool edited;
hat::State state() {
  auto &p = livePlayer();
  auto h = mm160::position(p.song, lane);
  hat::State s;
  s.sound = !muted;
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
bool action(void *, hat::Action e) {
  auto &p = livePlayer();
  switch (e.kind) {
  case hat::Sound:
    if (e.a && p.graph.muted() && !p.resume())
      return false;
    mute(!e.a);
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
    mute(1);
    cmd(1, 0, 0, 0);
    heldMask = 0;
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
    edited |= !p.error;
    if (p.error)
      static_cast<apc::State &>(s) = old;
    return p.good();
  }
  }
  return false;
}
hat::Surface surface(Rate, action, nullptr);
bool file(const char *name) {
  auto f = fopen(name, "rb");
  if (!f)
    return false;
  fseek(f, 0, SEEK_END);
  long len = ftell(f);
  rewind(f);
  bool ok =
      len > 0 && len <= cap && fread(buffer(len), 1, len, f) == unsigned(len);
  fclose(f);
  return ok;
}
void binary(const void *data, unsigned n) {
  printf("ok %u\n", n);
  fwrite(data, 1, n, stdout);
}
bool changed() {
  surface = hat::Surface(Rate, action, nullptr);
  heldMask = 0;
  mute(1);
  return cmd(0, 1, 0, 0) && cmd(19, 0, 12, 0) && cmd(19, 1, 12, 0);
}
bool validate() {
  std::unique_ptr<Deck> test(new Deck);
  test->image.swap(transfer);
  if (!test->open()) {
    error(test->p.error);
    return false;
  }
  return true;
}
void dispatch(const char *line) {
  char key[24]{};
  int a = 0, b = 0, c = 0, d = 0;
  int n = sscanf(line, "%23s%d%d%d%d", key, &a, &b, &c, &d) - 1;
  auto is = [&](const char *s, int count = 0) {
    return n == count && !strcmp(s, key);
  };
  auto &p = livePlayer();
  bool ok = false;
  info.clear();
  if (is("render", 1) && a == 480) {
    if (wantScreen) {
      hat::Byte keys = 0;
      bool available = buttons.read(keys, retry % 200 == 0);
      if (!available || !surface.sample(p.frame(), keys, state()))
        surface.lost(p.frame());
      if (retry++ % 5 == 0)
        panelStatus = lcd::publish({surface.screen(state()), available}) &&
                      access(lcd::ready, F_OK) == 0 ? 1 : 3;
    }
    auto data = render();
    printf("%d %d %d\n", !muted, p.graph.muted(),
           int(info.empty()) | (edited ? 2 : 0));
    edited = false;
    fwrite(data, 1, 1920, stdout);
    return;
  }
  if (is("status") || is("lights", 1) || is("view", 1)) {
    int v[352];
    Byte f[293];
    view(v, f, a & 1);
    if (is("lights", 1))
      binary(f, sizeof f);
    else if (is("view", 1))
      binary(v, sizeof v);
    else
      printf(
          "enabled=%d slots=%d panic=%d running=%d frame=%d step=%d first=%d "
          "rows=%d take=%d previous=%d pending=%d queued_dub=%d scene=%d "
          "chain=%d length=%d program=%d voices=%d hat=%d held=%u\n",
          !muted, v[3], v[2], v[6], v[0], v[7] + 1,
          surface.screen(state()).first + 1, v[36], v[14], v[37], v[16], v[18],
          v[351], v[345], v[344], v[256], v[5], panelStatus,
          p.graph.held());
    return;
  }
  if (is("save")) {
    auto len = storeProject();
    if (len && len <= cap) {
      binary(projectData(), len);
      return;
    }
    if (len > cap)
      error("32 MiB project limit");
  } else if ((is("load", 1) || is("verify", 1)) && unsigned(a) <= cap) {
    if (a && fread(buffer(a), 1, a, stdin) != unsigned(a))
      std::abort();
    if (a || file("pack/Crossing.mmp"))
      ok = is("verify", 1) ? validate() : loadProject() && changed();
  } else if (is("mute") || is("enable")) {
    ok = is("mute") || !p.graph.muted() || cmd(2, 0, 0, 0);
    if (ok)
      mute(is("mute"));
  } else if (is("panic"))
    ok = action(nullptr, {p.frame(), hat::Panic});
  else if (is("attach", 1) || is("detach", 1))
    ok = cmd(20, a, 0, 0);
  else if (is("sample", 1))
    ok = surface.sample(p.frame(), a, state());
  else if (is("lane", 1) && unsigned(a) < 8) {
    lane = a;
    ok = true;
  } else if (is("midi", 4) && a >= 101 && a <= 106)
    ok = cmd(a, b, c, d);
  else if (is("op", 4) && a >= 1 && a <= 35 && (a != 7 || unsigned(b) <= 60))
    ok = cmd(a, b, c, d);
  else if (is("end")) {
    p.song.endTake();
    ok = true;
  }
  if (ok)
    puts("ok");
  else
    printf("error %s\n", info.empty() ? "refused" : message());
}
} // namespace
int main(int argc, char **argv) {
  if (!file("pack/Pocket.pcm") || !install(0) ||
      !file("pack/GM/TimGM6mb.sf2") || !install(1) ||
      !file("pack/Crossing.mmp") || !loadProject() || !changed())
    return 2;
  if (argc == 2 && !strcmp(argv[1], "--hat"))
    wantScreen = true;
  char line[256];
  while (fgets(line, sizeof line, stdin)) {
    dispatch(line);
    fflush(stdout);
  }
  surface.lost(livePlayer().frame());
}
