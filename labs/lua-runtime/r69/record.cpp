// Adapted from R47 console.cpp. One applied settings owner across all Lua states.
#include "record.hpp"
namespace recording {
mini::Sequencer song;
Owner &owner() {
  static Owner deck(song, 7);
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
void install(lua_State *L) {
  lua_createtable(L, 0, 1);
  lua_pushcfunction(L, start);
  lua_setfield(L, -2, "recordStart");
  lua_setfield(L, -2, "seq");
}
} // namespace recording
