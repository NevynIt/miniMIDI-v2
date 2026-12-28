#pragma once
#include "support.hpp"
#include <cassert>
#include <cstdio>
extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}
namespace cue {

// Accumulate four beat energies from a synthetic analysis export.
// Scratch strings and explicit collection deliberately exercise variable work.
constexpr char script[] = R"(
local energy={0,0,0,0}
for i=0,4095 do
 local b=i%4+1
 local peak=({11,7,2,9})[b]+i%3
 energy[b]=energy[b]+peak*peak
 local label="slice-"..i.."-"..peak
 if i%128==0 then collectgarbage("step", 8) end
end
local best=1
for i=2,4 do if energy[i]<energy[best] then best=i end end
local applied=cue(best)
assert(applied==best)
return applied
)";

struct Offline {
  lua_State *root = nullptr;
  lua_State *thread = nullptr;
  Mail mail{};
  int answer = 0;
  static Offline &self(lua_State *L) {
    return **static_cast<Offline **>(lua_getextraspace(L));
  }
  static int reply(lua_State *L, int, lua_KContext) {
    lua_pushinteger(L, self(L).mail.reply);
    return 1;
  }
  static int post(lua_State *L) {
    auto n = luaL_checkinteger(L, 1);
    if (n < 1 || n > 4)
      return luaL_error(L, "invalid cue");
    self(L).mail = {int(n), 0, true};
    return lua_yieldk(L, 0, 0, reply);
  }
  static void expire(lua_State *L, lua_Debug *) { lua_yield(L, 0); }
  void init(const char *text) {
    root = luaL_newstate();
    assert(root);
    luaL_requiref(root, "_G", luaopen_base, 1);
    lua_pop(root, 1);
    lua_register(root, "cue", post);
    thread = lua_newthread(root); // pinned by root stack
    *static_cast<Offline **>(lua_getextraspace(thread)) = this;
    assert(luaL_loadstring(thread, text) == LUA_OK);
    lua_sethook(thread, expire, LUA_MASKCOUNT, 500);
  }
  Phase resume(Cycles grant) noexcept {
    if (grant || mail.waiting)
      return Phase::failed;
    int count = 0;
    int s = lua_resume(thread, nullptr, 0, &count);
    if (s == LUA_YIELD && count == 0)
      return mail.waiting ? Phase::waiting : Phase::ready;
    if (s != LUA_OK || count != 1 || !lua_isinteger(thread, -1))
      return Phase::failed;
    answer = int(lua_tointeger(thread, -1));
    return Phase::done;
  }
  void close() {
    lua_close(root);
    root = thread = nullptr;
  }
};
} // namespace cue
