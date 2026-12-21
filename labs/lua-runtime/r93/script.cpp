#include "route.hpp"
#include <climits>
#include <lua.hpp>
#if MM_LEASE_STACK
#include "../pico/stack.hpp"
#endif
namespace routing {
namespace {
constexpr const char *links[]{"USB", "TDM", nullptr};
uint8_t readField(lua_State *L, int at, uint8_t mask) {
  if (mask == Link) return uint8_t(luaL_checkoption(L, at, nullptr, links));
  luaL_checktype(L, at, LUA_TBOOLEAN);
  return lua_toboolean(L, at) ? mask : 0;
}
Edit field(lua_State *L, int at) {
  uint8_t mask = 1u << luaL_checkoption(L, at, nullptr, fields);
  return {0, mask, readField(L, at + 1, mask)};
}
struct Loader {
  mm::View source;
  Plan draft{};
  bool scene = false;
};
int append(lua_State *L) {
  auto &l = *static_cast<Loader *>(lua_touserdata(L, lua_upvalueindex(1)));
  Edit e{};
  if (lua_toboolean(L, lua_upvalueindex(2))) {
    luaL_checktype(L, 1, LUA_TTABLE);
    if (lua_gettop(L) != 1 || l.draft.count) return luaL_error(L, "one scene only");
    e.mask = All;
    for (unsigned i = 0; i < 4; i++) {
      lua_getfield(L, 1, fields[i]);
      e.value |= readField(L, -1, 1u << i);
      lua_pop(L, 1);
    }
    l.scene = true;
  } else {
    if (lua_gettop(L) != 3 || l.scene) return luaL_error(L, "expected frame, route and value");
    auto at = luaL_checkinteger(L, 1);
    if (at < 0 || at > UINT16_MAX) return luaL_error(L, "frame range");
    e = field(L, 2);
    e.frame = uint16_t(at);
  }
  if (!l.draft.append(e)) return luaL_error(L, "eight edits, in order from zero on 32-frame boundaries");
  return 0;
}
void limit(lua_State *L, lua_Debug *) {
  luaL_error(L, "instruction limit");
}
int load(lua_State *L) {
  auto &l = *static_cast<Loader *>(lua_touserdata(L, 1));
  lua_newtable(L);
  lua_newtable(L);
  for (int i : {0, 1}) {
    lua_pushlightuserdata(L, &l);
    lua_pushboolean(L, i);
    lua_pushcclosure(L, append, 2);
    lua_setfield(L, -2, i ? "scene" : "at");
  }
  lua_setfield(L, -2, "patch");
  lua_setglobal(L, "mm");
  if (luaL_loadbufferx(L, l.source.data(), l.source.size(), "routing", "t") != LUA_OK)
    return lua_error(L);
  lua_sethook(L, limit, LUA_MASKCOUNT, 4096);
  lua_call(L, 0, 0);
  return 0;
}
int empty(lua_State *) {
  return 0;
}
const char *literal(uint8_t bit, uint8_t value) {
  if (bit == Link) return value & Link ? "\"TDM\"" : "\"USB\"";
  return value & bit ? "true" : "false";
}
Rack &attached(lua_State *L) {
  auto *r = (*static_cast<mm::Job **>(lua_getextraspace(L)))->station->routes;
  if (!r) luaL_error(L, "patch unavailable");
  return *r;
}
int reply(lua_State *L, const char *status) {
  auto r = attached(L).read();
  lua_pushstring(L, status);
  lua_pushinteger(L, r.revision);
  lua_pushstring(L, links[r.graph & Link]);
  for (uint8_t b : {Main, Cue, Bed})
    lua_pushboolean(L, r.graph & b);
  return 6;
}
int read(lua_State *L) {
  return reply(L, "read");
}
int set(lua_State *L) {
  auto &rack = attached(L);
  return reply(L, name(rack.apply(field(L, 1))));
}
} // namespace
void mount(lua_State *L) {
  static const luaL_Reg api[] = {{"set", set}, {"read", read}, {nullptr, nullptr}};
  luaL_newlib(L, api);
  lua_setfield(L, -2, "patch");
}
std::string exportLua(const Plan &p) {
  std::string text;
  if (p.count == 1 && p.edits[0].mask == All) {
    auto v = p.edits[0].value;
    text = "mm.patch.scene {\n";
    for (unsigned i = 0; i < 4; i++) {
      text += "  ";
      text += fields[i];
      text += " = ";
      text += literal(1u << i, v);
      text += ",\n";
    }
    return text + "}\n";
  }
  for (unsigned n = 0; n < p.count; n++) {
    auto e = p.edits[n];
    unsigned idx = 0;
    while (idx < 4 && e.mask != (1u << idx))
      ++idx;
    if (idx == 4) return {};
    text += "mm.patch.at(" + std::to_string(e.frame) + ", \"" + fields[idx] + "\", " +
            literal(e.mask, e.value) + ")\n";
  }
  return text;
}
const char *compile(mm::Station &s, mm::View text, Plan &target) {
  constexpr unsigned id = mm::nslots + 2; // R86 occupies the first two private bits
  static_assert(id < sizeof(s.openMask) * 8);
  if (text.empty() || text.size() > 2048) return "use 1–2048 source bytes";
  auto &pool = s.synth.memory;
  if (pool.free() < sizeof(mm::Job) || (s.openMask & (1u << id))) return "busy";
  mm::Job j;
  j.id = id;
  j.limit = 16384;
  j.station = &s;
  pool.contexts += sizeof(j);
  if (!j.openWith(empty)) return "insufficient memory";
  Loader loader{text};
  auto exec = [&]() {
    lua_pushcfunction(j.state, load);
    lua_pushlightuserdata(j.state, &loader);
    int rc = lua_pcall(j.state, 1, 0, 0);
    lua_sethook(j.state, nullptr, 0, 0);
    return rc == LUA_OK;
  };
#if MM_LEASE_STACK
  bool ok = mm::onStack(s, exec);
#else
  bool ok = exec();
#endif
  if (!ok || !loader.draft.count) return "invalid or over-budget routing script";
  target = loader.draft;
  return nullptr;
}
} // namespace routing
