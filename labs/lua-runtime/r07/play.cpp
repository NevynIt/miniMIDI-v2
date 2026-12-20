// One offline project. Only the sequencer and its destinations survive a Lua invocation.
#include "control.hpp"
#include "group.hpp"
#include "r04/project.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <lua.hpp>
#include <string_view>
using namespace patchbay;
#ifdef NDEBUG
#error This experiment requires assertions
#endif
namespace {
mini::Sequencer song;
mini::CueTrack cues;
Engine engine;
glasshouse::Group ports;
sweep::Hold sweepState;
FILE *input;
FILE *delivered;
bool loaded, armed, playing, glass, dirty;
int instrument, effect, side = -1;
unsigned bindings, order;
const char *run;
size_t live, peak;
void *allocate(void *, void *p, size_t old, size_t n) {
  if (!p) old = 0;
  if (!n) {
    live -= old;
    free(p);
    return nullptr;
  }
  if (live - old + n > 32768) return nullptr;
  auto q = realloc(p, n);
  if (q) {
    live = live - old + n;
    if (live > peak) peak = live;
  }
  return q;
}
int selectProgram(lua_State *L) {
  auto name = std::string_view(luaL_checkstring(L, 1));
  bool fx = lua_toboolean(L, lua_upvalueindex(1));
  int id = fx ? (name == "Room"     ? 20
                 : name == "Echo"   ? 21
                 : name == "Velvet" ? 22
                                    : 0)
              : (name == "Felt"    ? 10
                 : name == "Glass" ? 11
                 : name == "Orbit" ? 12
                                   : 0);
  if (!id) return luaL_error(L, "unprepared program: %s", lua_tostring(L, 1));
  (fx ? effect : instrument) = id;
  dirty = true;
  return 0;
}
int bind(lua_State *L) {
  auto src = std::string_view(luaL_checkstring(L, 1)), dst = std::string_view(luaL_checkstring(L, 2));
  int bit = src == "pan" && dst == "Sweep"           ? 1
            : src == "triangle" && dst == "filter74" ? 2
            : src == "triangle" && dst == "delay"    ? 4
                                                     : 0;
  if (!bit) return luaL_error(L, "unknown control");
  bindings |= bit;
  return 0;
}
int wire(lua_State *L) {
  auto a = std::string_view(luaL_checkstring(L, 1)), b = std::string_view(luaL_checkstring(L, 2));
  int dest = a == "keys2"    ? (b == "chord"    ? 0
                                : b == "direct" ? 1
                                                : -1)
             : a == "track0" ? (b == "guestA"   ? 0
                                : b == "guestB" ? 1
                                                : -1)
                             : -1;
  if (dest < 0) return luaL_error(L, "unknown port");
  side = dest;
  dirty = true;
  return 0;
}
int load(lua_State *L) {
  if (playing || armed) return luaL_error(L, "already playing");
  auto name = std::string_view(luaL_checkstring(L, 1));
  glass = name == "switch.sqc";
  if (!glass && name != "afterglow.sqc") return luaL_error(L, "unknown score");
  input = fopen(glass ? "build-r07/score/r04/fixtures/switch.sqc" : "build-r07/afterglow.sqc", "rb");
  if (!input) return luaL_error(L, "missing file");
  loaded =
      mini::score::load(song, cues, [](void *dst, unsigned n) { return fread(dst, 1, n, input) == n; }) &&
      fgetc(input) == EOF;
  fclose(input);
  if (!loaded) return luaL_error(L, "bad score");
  return 0;
}
int start(lua_State *L) {
  if (!loaded || side < 0 || !instrument || !effect || (glass ? !(bindings & 1) : (bindings & 6) != 6))
    return luaL_error(L, "incomplete setup");
  armed = true;
  return 0;
}
bool execute(const char *path) {
  auto L = lua_newstate(allocate, nullptr);
  assert(L);
  lua_newtable(L);
  lua_newtable(L);
  for (int i = 0; i < 2; i++) {
    lua_pushboolean(L, i);
    lua_pushcclosure(L, selectProgram, 1);
    lua_setfield(L, -2, i ? "effect" : "instrument");
  }
  const luaL_Reg api[] = {
      {"wire", wire}, {"bind", bind}, {"load", load}, {"start", start}, {nullptr, nullptr}};
  luaL_setfuncs(L, api, 0);
  lua_setfield(L, -2, "project");
  lua_setglobal(L, "mm");
  lua_sethook(
      L, [](lua_State *state, lua_Debug *) { luaL_error(state, "setup budget"); }, LUA_MASKCOUNT, 20000);
  bool ok = (luaL_loadfilex(L, path, "t") == LUA_OK && lua_pcall(L, 0, 0, 0) == LUA_OK);
  if (!ok) fprintf(stderr, "%s\n", lua_tostring(L, -1));
  lua_close(L);
  assert(!live);
  fprintf(stderr, "%s peak=%zu remaining=%zu\n", path ? path : "stdin", peak, live);
  peak = 0;
  if (ok && armed) {
    song.play();
    playing = true;
  }
  armed = false;
  return ok;
}
void log(mini::Frame f, mini::Tick t, const char *event, int a, int b = 0, int track = -1,
         int status = 0) {
  auto v = sweepState.tick();
  printf("%s,%u,%llu,%lld,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", run, order++, (unsigned long long)f,
         (long long)t, event, a, b, instrument, effect, side, v.colour, v.feedback, v.pan, track, status);
}
int scene = -1, minor, filter, delay, brightness;
void cue(void *, const mini::CueOutput &c) {
  using K = mini::CueKind;
  auto f = c.frame;
  auto t = c.at;
  int x = c.value;
  switch (c.kind) {
  case K::Tempo:
    log(f, t, "tempo", x);
    break;
  case K::Instrument:
    assert(x == 10 || x == 11);
    instrument = x;
    log(f, t, "instrument", x);
    break;
  case K::Effect:
    assert(x == 20 || x == 21);
    effect = x;
    dirty = true;
    log(f, t, "effect", x);
    break;
  case K::Routes:
    assert(x == 0 || x == 1);
    side = x;
    dirty = true;
    log(f, t, "group", x);
    break;
  case K::Parameter:
    switch (c.target) {
    case 1:
    case 2:
      if (bindings & 1)
        sweepState.write({f, order, int16_t(x), c.target == 1 ? sweep::Sweep : sweep::Colour});
      log(f, t, "parameter", c.target, x);
      break;
    case 3:
      scene = x;
      log(f, t, "scene", x);
      break;
    case 4:
      minor = x;
      log(f, t, "minor", x);
      break;
    case 5:
      if (bindings & 2) {
        filter = 11 + 9 * x;
        log(f, t, "filter74", filter);
      }
      if (bindings & 4) {
        delay = 26 + 5 * x;
        log(f, t, "delay", delay);
      }
      break;
    case 6:
      brightness = x;
      log(f, t, "cc74", x);
      break;
    default:
      abort();
    }
  }
}
Event events[32];
unsigned count;
mini::Frame frame;
void midi(void *, const mini::Output &o) {
  auto m = o.midi;
  bool send = o.track == (glass ? 0 : 7);
  if (send) {
    assert(count < 32);
    events[count++] = {uint8_t(o.frame - frame), m.status, m.a, m.b};
    if (glass && m.status == 176 && m.a == 74) sweepState.write({o.frame, order, m.b, sweep::CC74});
  }
  log(o.frame, o.position,
      send ? (m.on()            ? "on"
              : m.off()         ? "off"
              : m.status == 192 ? "pc"
                                : "cc")
           : "orbit",
      m.a, m.b, o.track, m.status);
}
void marker(void *, Block &b, unsigned, Parameter token) {
  b.pcm[0] = token;
}
void advance(unsigned width) {
  assert(!live && playing);
  frame = song.transport().frame;
  count = 0;
  song.advance(width);
  if (scene >= 0) {
    assert(song.request({mini::Op::Scene, {0, scene}, mini::When::NextBar}));
    scene = -1;
  }
  if (dirty) {
    assert(ports.select(engine, {Kind::audio, marker, nullptr, Parameter(effect)}, side) == Error::ok);
    dirty = false;
  }
  assert(engine.begin(width) == Error::ok);
  for (unsigned i = 0; i < count; i++)
    assert(engine.send(ports.track, events[i]) == Error::ok);
  assert(engine.run() == Error::ok);
  assert(engine.block(ports.bus[side]).pcm[0] == effect);
  auto &guest = engine.block(ports.guest[side]);
  assert(guest.count == count && !engine.block(ports.guest[1 - side]).count);
  // A memory sink for the monophonic Keys 2 line. Model the installed
  // processor's root, moving third and fifth on the connected guest only.
  if (!glass)
    for (unsigned i = 0; i < count; i++) {
      auto m = guest.events[i];
      assert(instrument == 12 && effect == 22);
      for (int interval : {0, minor >= 64 ? 3 : 4, 7}) {
        fprintf(delivered, "%llu,%u,%d,%u,%d,%d,%d,%d\n", (unsigned long long)(frame + m.offset),
                m.status, m.a + interval, m.b, side, filter, delay, brightness);
        if (side) break;
      }
    }
}
} // namespace
int main(int argc, char **argv) {
  fprintf(stderr, "Host bytes player=%zu cues=%zu engine=%zu\n", sizeof song, sizeof cues, sizeof engine);
  auto src = engine.node(), sink = engine.node();
  auto out = [&](Kind k) { return engine.port(src, Side::source, k, "out"); };
  auto in = [&](Kind k) { return engine.port(sink, Side::sink, k, "in"); };
  ports = {out(Kind::midi),
           out(Kind::audio),
           {in(Kind::midi), in(Kind::midi)},
           {in(Kind::audio), in(Kind::audio)}};
  run = argc > 1 ? argv[1] : "afterglow";
  assert(!execute("r07/error.lua") && !playing && !instrument);
  bool interactive = argc > 1 && std::string_view(run) == "edit";
  assert(execute(argc > 1 && !interactive ? "r07/switch.lua" : "r07/afterglow.lua"));
  song.attach({nullptr, midi, nullptr, cue});
  if (glass) {
    bool jump = std::string_view(run) == "jump";
    for (unsigned i = 0; i < (jump ? 144000 : 900000); i += 48) {
      if (jump && i == 96000) {
        assert(song.seek(128 * mini::step));
        log(i, 128 * mini::step, "jump", 0);
      }
      advance(48);
    }
  } else {
    delivered = fopen("build-r07/notes.csv", "w");
    assert(delivered);
    // First frame at the two-pass boundary is still unserved.
    constexpr mini::Frame boundary = (256ULL * 720000 + 108) / 109;
    while (song.transport().frame < boundary)
      advance(std::min<mini::Frame>(48, boundary - song.transport().frame));
    if (interactive) fprintf(stderr, "Enter a Lua edit then EOF\n");
    if (!execute(interactive ? nullptr : "r07/edit.lua")) {
      fclose(delivered);
      return 1;
    }
    while (song.transport().frame < boundary + 47000)
      advance(48);
    fclose(delivered);
  }
}
