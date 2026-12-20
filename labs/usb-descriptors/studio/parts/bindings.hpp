#pragma once
// Include after lua.hpp at file scope. The integrator owns both callbacks.
#include <cstring>
namespace studio {
bool control(const char *line);
int read(const char *field, unsigned index);
void routeKeys(bool chord);
namespace lua_api {
inline int route(lua_State *L) {
  auto from = luaL_checkstring(L, 1);
  auto to = luaL_checkstring(L, 2);
  if (strcmp(from, "keys2") || (strcmp(to, "chord") && strcmp(to, "direct")))
    return luaL_error(L, "unknown cable");
  routeKeys(!strcmp(to, "chord"));
  return 0;
}
// Only permit synchronous musical edits. Never re-enter the shell, storage,
// program loader or job lifecycle from a live Lua frame.
inline bool allowed(const char *s) {
  constexpr char verbs[] =
      "key cc program audio bus strip master param minor harmony wire ferry scene lead follow start sequence halt "
      "tempo mute mix take undo capture arp fx normal score";
  const auto n = std::strcspn(s, " ");
  for (const char *v = verbs; *v;) {
    auto len = std::strcspn(v, " ");
    if (len == n && !std::memcmp(v, s, n)) return true;
    v += len;
    if (*v) ++v;
  }
  return false;
}
inline int send(lua_State *L) {
  size_t len;
  luaL_checktype(L, 1, LUA_TSTRING);
  auto s = lua_tolstring(L, 1, &len);
  char cmd[768];
  if (!len || len >= sizeof cmd) return luaL_error(L, "expected 1..767 ASCII bytes");
  for (size_t i = 0; i < len; ++i)
    if (s[i] < 32 || s[i] > 126) return luaL_error(L, "expected one printable command");
  if (!allowed(s)) return luaL_error(L, "unavailable from Studio Lua");
  std::memcpy(cmd, s, len);
  for (int i = 2; i <= lua_gettop(L); ++i) {
    auto v = luaL_checkinteger(L, i);
    if (v < 0 || v > 0xffffffffLL) return luaL_argerror(L, i, "expected uint32");
    char digits[10];
    unsigned count = 0, x = unsigned(v);
    do {
      digits[count++] = char('0' + x % 10);
    } while ((x /= 10));
    if (len + 1 + count >= sizeof cmd) return luaL_error(L, "command too long");
    cmd[len++] = ' ';
    while (count)
      cmd[len++] = digits[--count];
  }
  cmd[len] = 0;
  lua_pushboolean(L, control(cmd));
  return 1;
}
inline int get(lua_State *L) {
  size_t n;
  luaL_checktype(L, 1, LUA_TSTRING);
  auto key = lua_tolstring(L, 1, &n);
  auto i = luaL_optinteger(L, 2, 0);
  if (!n || n > 63 || std::memchr(key, 0, n) || i < 0 || i > 255)
    return luaL_error(L, "invalid field or index");
  int v = read(key, unsigned(i));
  if (v == -1)
    lua_pushnil(L);
  else
    lua_pushinteger(L, static_cast<unsigned>(v));
  return 1;
}
inline int clock(lua_State *L) {
  int position = read("seq", 3), bpm = read("seq", 2), playing = read("seq", 1);
  if (position < 0 || bpm <= 0 || playing < 0) return luaL_error(L, "transport unavailable");
  lua_pushinteger(L, position);
  lua_pushinteger(L, bpm);
  lua_pushboolean(L, playing != 0);
  return 3;
}
} // namespace lua_api
inline void bindings(lua_State *L) {
  static const luaL_Reg api[] = {
      {"send", lua_api::send}, {"get", lua_api::get}, {"clock", lua_api::clock}, {nullptr, nullptr}};
  luaL_newlib(L, api);
  lua_setfield(L, -2, "studio");
  lua_newtable(L);
  lua_pushcfunction(L, lua_api::route);
  lua_setfield(L, -2, "wire");
  lua_setfield(L, -2, "project");
}
} // namespace studio
