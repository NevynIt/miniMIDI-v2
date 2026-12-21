// Adapted from r93/script.cpp. Disposable host-only Lua 5.4.8 authoring.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <lua.hpp>

namespace author {
struct Phrase {
  uint8_t bytes[64]{};
  size_t live = 0, peak = 0;
  unsigned count = 0;
  char error[128]{};
  static constexpr size_t budget = 16384;
  static void *resize(void *ctx, void *ptr, size_t old, size_t n) {
    auto &p = *static_cast<Phrase *>(ctx);
    if (!ptr) old = 0;
    if (!n) {
      std::free(ptr);
      p.live -= old;
      return nullptr;
    }
    if (n > budget - (p.live - old)) return nullptr;
    auto *newp = std::realloc(ptr, n);
    if (newp) {
      p.live = p.live - old + n;
      if (p.live > p.peak) p.peak = p.live;
    }
    return newp;
  }
  static int note(lua_State *L) {
    auto &p = **static_cast<Phrase **>(lua_getextraspace(L));
    if (lua_gettop(L) != 3 || !lua_isinteger(L, 1) || !lua_isinteger(L, 2) || !lua_isinteger(L, 3))
      return luaL_error(L, "expected mm.note(step, key, velocity)");
    auto at = lua_tointeger(L, 1), key = lua_tointeger(L, 2), vel = lua_tointeger(L, 3);
    if (at < 0 || at >= 32 || key < 0 || key > 127 || vel < 1 || vel > 127)
      return luaL_error(L, "step 0–31, key 0–127, velocity 1–127");
    if (p.bytes[at * 2 + 1]) return luaL_error(L, "one note per cell");
    p.bytes[at * 2] = key;
    p.bytes[at * 2 + 1] = vel;
    p.count++;
    return 0;
  }
  static int load(lua_State *L) {
    auto *src = static_cast<const char *>(lua_touserdata(L, 1));
    lua_createtable(L, 0, 1);
    lua_pushcfunction(L, note);
    lua_setfield(L, -2, "note");
    lua_setglobal(L, "mm");
    if (luaL_loadbufferx(L, src, std::strlen(src), "=phrase", "t") != LUA_OK) return lua_error(L);
    lua_sethook(
        L, [](lua_State *l, lua_Debug *) { luaL_error(l, "instruction limit"); }, LUA_MASKCOUNT, 4096);
    lua_call(L, 0, 0);
    return 0;
  }
  bool compile(const char *src) {
    *this = {};
    if (!src || std::strlen(src) > 1024) {
      std::strcpy(error, "1024 source bytes maximum");
      return false;
    }
    lua_State *l = lua_newstate(resize, this);
    if (!l) {
      std::strcpy(error, "Lua memory limit");
      return false;
    }
    *static_cast<Phrase **>(lua_getextraspace(l)) = this;
    lua_pushcfunction(l, load);
    lua_pushlightuserdata(l, const_cast<char *>(src));
    bool ok = lua_pcall(l, 1, 0, 0) == LUA_OK;
    if (!ok) {
      const char *why = lua_tostring(l, -1);
      std::snprintf(error, sizeof error, "%s", why ? why : "Lua rejected the phrase");
      std::memset(bytes, 0, sizeof bytes);
      count = 0;
    }
    lua_close(l);
    return ok;
  }
};
} // namespace author
