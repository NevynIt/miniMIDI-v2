// Adapted from R47 console.cpp. One applied settings owner across all Lua states.
#include "record.hpp"
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif
namespace recording {
mini::Sequencer song;
#ifdef __EMSCRIPTEN__
// Browser only. Monitor the actual sequencer output, including Lua expressions,
// partial commands once completed, and notes read back from a recorded take.
EM_JS(void, preview, (int key, int velocity), {
  if (Module["onNote"]) Module["onNote"](key, velocity);
});
static void monitor(void *, const mini::Output &out) {
  const auto &m = out.midi;
  if (m.on() || m.off()) preview(m.a, m.on() ? m.b : 0);
}
#endif
Owner &owner() {
#ifdef __EMSCRIPTEN__
  static Owner deck(song, 7, {nullptr, monitor});
#else
  static Owner deck(song, 7);
#endif
  return deck;
}
static int start(lua_State *L) {
  auto &deck = owner();
  const char *reply = "read";
  if (lua_gettop(L)) {
    if (lua_gettop(L) != 1) return luaL_error(L, "one mode");
    const char *modes[] = {"play", "firstNote", nullptr};
    auto settings = deck.read().settings;
    settings.start = mini::RecordStart(luaL_checkoption(L, 1, nullptr, modes));
    auto r = deck.configure(settings);
    reply = r ? "applied" : r.status == mini::Status::Busy ? "busy" : "invalid";
  }
  auto applied = deck.read();
  lua_pushstring(L, reply);
  lua_pushstring(L, applied.settings.start == mini::RecordStart::Play ? "play" : "firstNote");
  lua_pushinteger(L, applied.revision);
  return 3;
}
// These commands operate on the same transport as recordStart. No audio sink is needed.
static int state(lua_State *L) {
  auto s = owner().read();
  lua_pushboolean(L, s.transport.playing);
  lua_pushinteger(L, s.armed.track);
  lua_pushinteger(L, s.transport.recorder);
  lua_pushinteger(L, s.transport.frame);
  lua_pushinteger(L, song.rows());
  return 5;
}
static int record(lua_State *L) {
  auto track = luaL_checkinteger(L, 1);
  luaL_argcheck(L, track >= 0 && track < mini::tracks, 1, "track out of range");
  lua_pushboolean(L, bool(owner().record(unsigned(track))));
  return 1;
}
static int note(lua_State *L) {
  auto key = luaL_checkinteger(L, 1), velocity = luaL_checkinteger(L, 2);
  luaL_argcheck(L, key >= 0 && key <= 127, 1, "key out of range");
  luaL_argcheck(L, velocity >= 0 && velocity <= 127, 2, "velocity out of range");
  lua_pushboolean(L, bool(owner().input(mini::Midi::note(key, velocity))));
  return 1;
}
static int play(lua_State *L) {
  lua_pushboolean(L, bool(owner().play()));
  return 1;
}
static int stop(lua_State *L) {
  owner().stop();
  return state(L);
}
void install(lua_State *L) {
  static const luaL_Reg api[] = {{"recordStart", start}, {"state", state}, {"record", record},
                                 {"note", note},         {"play", play},   {"stop", stop},
                                 {nullptr, nullptr}};
  luaL_newlib(L, api);
  lua_setfield(L, -2, "seq");
}
} // namespace recording
