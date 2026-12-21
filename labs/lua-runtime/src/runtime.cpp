// miniMIDI module registration and CLI conventions adapted from mod_Lua.cpp.
// Bindings use non-owning views and POD locals across Lua calls. lua_error and
// allocation failures may longjmp, so C++ owned scratch lives on the job.
#include "pack.hpp"
#include "station.hpp"
#if MM_R93
#include "route.hpp"
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <lua.hpp>
#if MM_R69
#include "record.hpp"
#endif
#include <utility>
#if MM_LEASE_STACK
#include "../pico/stack.hpp"
#else
namespace mm {
template <typename F> bool onStack(Station &, F action) {
  return action();
}
} // namespace mm
#endif
namespace mm {
Settings &Job::config() {
  return staged ? *staged : station->synth.live;
}
namespace {
Job &job(lua_State *L) {
  return **static_cast<Job **>(lua_getextraspace(L));
}
void *allocate(void *ctx, void *ptr, size_t old, size_t bytes) {
  auto &j = *static_cast<Job *>(ctx);
  auto &s = *j.station;
  auto &pool = s.synth.memory;
  if (!ptr) old = 0; // for a new object osize is the Lua type tag
  if (!bytes) {
    std::free(ptr);
    pool.lua -= old;
    j.used -= old;
    return nullptr;
  }
  if (bytes > old) {
    size_t growth = bytes - old;
    if (growth > pool.free() || growth > j.limit - j.used || s.limits.failAfter == 0) return nullptr;
    if (s.limits.failAfter > 0) --s.limits.failAfter;
  }
  auto p = std::realloc(ptr, bytes);
  if (p) {
    pool.lua = pool.lua - old + bytes;
    j.used = j.used - old + bytes;
    j.peak = std::max(j.peak, j.used);
    pool.peak = std::max(pool.peak, pool.lua);
  }
  return p;
}
void timeslice(lua_State *L, lua_Debug *) {
  auto &j = job(L);
  j.instructions += lua_gethookcount(L);
  if (lua_isyieldable(L))
    lua_yield(L, 0);
  else if (j.instructions >= j.station->limits.maxInstructions)
    luaL_error(L, "instruction limit");
}
View str(lua_State *L, int at) {
  size_t n;
  luaL_checktype(L, at, LUA_TSTRING);
  auto s = lua_tolstring(L, at, &n);
  return {s, n};
}
int push(lua_State *L, View v) {
  lua_pushlstring(L, v.empty() ? "" : v.data(), v.size());
  return 1;
}
int integer(lua_State *L, int i, int min, int max) {
  auto val = luaL_checkinteger(L, i);
  if (val < min || val > max) luaL_argerror(L, i, "integer out of range");
  return int(val);
}
float real(lua_State *L, int i, double min, double max) {
  auto v = luaL_checknumber(L, i);
  if (!(v >= min && v <= max)) luaL_argerror(L, i, "number out of range");
  return float(v);
}
int print(lua_State *L) {
  auto &j = job(L);
  for (int i = 1, n = lua_gettop(L); i <= n; i++) {
    if (i > 1) j.print("\t");
    size_t size;
    auto s = luaL_tolstring(L, i, &size);
    j.print({s, size});
    lua_pop(L, 1);
  }
  j.print("\n");
  return 0;
}
int sleep(lua_State *L) {
  auto &j = job(L);
  auto n = integer(L, 1, 1, 86400000);
  j.wake = j.station->now + n;
  if (j.mode == Mode::Background) j.instructions = 0;
  return lua_yield(L, 0);
}
int timeNow(lua_State *L) {
  lua_pushinteger(L, job(L).station->now);
  return 1;
}
int note(lua_State *L) {
  int k = integer(L, 1, 0, 127), v = integer(L, 2, 0, 127);
  job(L).station->synth.note(k, v);
  return 0;
}
int panic(lua_State *L) {
  job(L).station->panic();
  return 0;
}
int midi(lua_State *L) {
  int p = integer(L, 1, 1, 16), s = integer(L, 2, 0, 255), a = integer(L, 3, 0, 255);
  int b = lua_isnoneornil(L, 4) ? 0 : integer(L, 4, 0, 255);
  job(L).station->synth.midi(p, s, a, b);
  return 0;
}
int route(lua_State *L) {
  auto &cfg = job(L).config();
  int p = integer(L, 1, 0, 16), t = integer(L, 2, -127, 127);
  cfg.cable = p;
  cfg.transpose = t;
  return 0;
}
int sequence(lua_State *L) {
  auto &cfg = job(L).config();
  luaL_checktype(L, 1, LUA_TTABLE);
  auto n = lua_rawlen(L, 1);
  if (n > 32) return luaL_error(L, "32 steps maximum");
  uint8_t tmp[32]{};
  for (size_t i = 0; i < n; ++i) {
    lua_rawgeti(L, 1, i + 1);
    tmp[i] = integer(L, -1, -1, 127);
    lua_pop(L, 1);
  }
  if (!lua_isnoneornil(L, 2)) cfg.bpm = real(L, 2, 1, 12000);
  std::memcpy(cfg.pattern, tmp, sizeof tmp);
  cfg.count = n;
  return 0;
}
int patch(lua_State *L) {
  auto &cfg = job(L).config();
  if (lua_gettop(L) && !cfg.select(str(L, 1))) return luaL_error(L, "unknown patch");
  return push(L, patches[cfg.patch].name);
}
int patchList(lua_State *L) {
  lua_newtable(L);
  int i = 0;
  for (auto &p : patches) {
    push(L, p.name);
    lua_rawseti(L, -2, ++i);
  }
  return 1;
}
int parameters(lua_State *L) {
  auto &cfg = job(L).config();
  lua_newtable(L);
  for (auto name :
       {View("gain"), View("delay_feedback"), patches[cfg.patch].a.name, patches[cfg.patch].b.name}) {
    if (auto v = cfg.parameter(name)) {
      push(L, name);
      lua_pushnumber(L, *v);
      lua_rawset(L, -3);
    }
  }
  return 1;
}
int get(lua_State *L) {
  auto p = job(L).config().parameter(str(L, 1));
  if (!p) return luaL_error(L, "unknown parameter");
  lua_pushnumber(L, *p);
  return 1;
}
int set(lua_State *L) {
  auto key = str(L, 1);
  auto v = luaL_checknumber(L, 2);
  if (!job(L).config().set(key, v)) return luaL_error(L, "unknown parameter or out of range");
  return 0;
}
int delay(lua_State *L) {
  auto &j = job(L);
  if (j.staged) return luaL_error(L, "resize the delay outside boot");
  if (!j.station->synth.reserveDelay(integer(L, 1, 0, 1 << 24)))
    return luaL_error(L, "delay memory unavailable");
  return 0;
}
int writeBuffer(lua_State *L) {
  auto &cfg = job(L).config();
  auto k = str(L, 1);
  int n = k == "wave1" ? waveLength : 128;
  int i = integer(L, 2, 0, n - 1);
  if (k == "wave1")
    cfg.wave[i] = integer(L, 3, -32768, 32767);
  else if (k == "velocity")
    cfg.velocity[i] = integer(L, 3, 0, 127);
  else if (k == "tuning")
    cfg.tuning[i] = real(L, 3, 0, 192000);
  else
    return luaL_error(L, "unknown buffer");
  return 0;
}
int readBuffer(lua_State *L) {
  auto &cfg = job(L).config();
  auto k = str(L, 1);
  int i = integer(L, 2, 0, k == "wave1" ? 1023 : 127);
  if (k == "wave1")
    lua_pushinteger(L, cfg.wave[i]);
  else if (k == "velocity")
    lua_pushinteger(L, cfg.velocity[i]);
  else if (k == "tuning")
    lua_pushnumber(L, cfg.tuning[i]);
  else
    return luaL_error(L, "unknown buffer");
  return 1;
}
int loadWave(lua_State *L) {
  auto s = str(L, 1);
  if (s.size() != 2048) return luaL_error(L, "expected 1024 little-endian i16 samples");
  auto &cfg = job(L).config();
  for (int i = 0; i < 1024; i++)
    cfg.wave[i] = int16_t(uint8_t(s[2 * i]) | (uint8_t(s[2 * i + 1]) << 8));
  return 0;
}
int record(lua_State *L) {
  auto &j = job(L);
  View k = str(L, 1);
  if (lua_gettop(L) != 2 && lua_gettop(L) != 3)
    return luaL_error(L, "expected name, optional id and bytes");
  if (lua_gettop(L) == 3) {
    auto id = integer(L, 2, 0, 255);
    j.scratch = k;
    j.scratch += '\0';
    j.scratch += char(id);
    k = j.scratch;
  }
  if (!j.config().record(k, str(L, lua_gettop(L) == 3 ? 3 : 2))) return luaL_error(L, "record limit");
  return 0;
}
int retrieve(lua_State *L) {
  auto &j = job(L);
  View k = str(L, 1);
  if (!lua_isnoneornil(L, 2)) {
    auto id = integer(L, 2, 0, 255);
    j.scratch = k;
    j.scratch += '\0';
    j.scratch += char(id);
    k = j.scratch;
  }
  auto &r = j.config().records;
  auto i = r.find(k);
  if (i == r.end()) {
    lua_pushnil(L);
    return 1;
  }
  return push(L, i->second);
}
int image(lua_State *L) {
  auto &j = job(L);
  j.scratch = j.config().encode();
  return push(L, j.scratch);
}
int install(lua_State *L) {
  auto &j = job(L);
  auto v = str(L, 1);
  bool ok = false;
  {
    auto c = std::make_unique<Settings>();
    ok = c->decode(v);
    if (ok) j.config() = std::move(*c);
  }
  if (!ok) return luaL_error(L, "invalid image");
  return 0;
}
int uartMode(lua_State *L) {
  auto &j = job(L);
  int p = integer(L, 1, 0, 1) + 1;
  auto &s = *j.station;
  if (lua_gettop(L) >= 2) {
    auto mode = str(L, 2);
    if (mode != "console" && mode != "binary") return luaL_error(L, "expected console or binary");
    if ((mode == "binary") != s.ports[p].binary) {
      if (s.jobs[p] || !s.ports[p].upload.empty()) return luaL_error(L, "port busy");
      s.disconnect(p);
      s.ports[p].binary = mode == "binary";
    }
  }
  return push(L, s.ports[p].binary ? "binary" : "console");
}
Port &uart(lua_State *L) {
  auto &p = job(L).station->ports[1 + integer(L, 1, 0, 1)];
  if (!p.binary) luaL_error(L, "UART needs binary mode");
  return p;
}
int uartWrite(lua_State *L) {
  auto &p = uart(L);
  auto data = str(L, 2);
  size_t before = p.output.size();
  p.write(data);
  lua_pushinteger(L, p.output.size() - before);
  return 1;
}
int uartRead(lua_State *L) {
  auto &s = uart(L).bytes;
  size_t n = lua_isnoneornil(L, 2) ? s.size() : integer(L, 2, 0, 32768);
  push(L, View(s).substr(0, n));
  s.erase(0, n);
  if (s.empty()) std::string{}.swap(s);
  return 1;
}
int readFile(lua_State *L) {
  auto &j = job(L);
  View data;
  if (!j.station->files.read(resolve(j.cwd, str(L, 1)), data)) {
    lua_pushnil(L);
    return 1;
  }
  return push(L, data);
}
int putFile(lua_State *L) {
  auto &j = job(L);
  auto name = str(L, 1), val = str(L, 2);
  if (!j.station->files.put(resolve(j.cwd, name), val)) return luaL_error(L, "write refused");
  return 0;
}
int removeFile(lua_State *L) {
  auto &j = job(L);
  bool ok = j.station->files.remove(resolve(j.cwd, str(L, 1)));
  lua_pushboolean(L, ok);
  return 1;
}
int listFiles(lua_State *L) {
  auto &j = job(L);
  if (!j.station->files.list(resolve(j.cwd, lua_gettop(L) ? str(L, 1) : View{}), j.listing))
    return luaL_error(L, "unknown folder");
  lua_createtable(L, int(j.listing.size()), 0);
  int i = 0;
  for (auto &entry : j.listing) {
    push(L, entry.name);
    lua_rawseti(L, -2, ++i);
  }
  j.listing.clear();
  return 1;
}
int stats(lua_State *L) {
  auto &j = job(L);
  auto &s = j.station->synth;
  auto snapshot = s.memory;
  auto self = j.used;
  lua_newtable(L);
  auto field = [&](const char *name, uint64_t v) {
    lua_pushinteger(L, v);
    lua_setfield(L, -2, name);
  };
  field("lua", snapshot.lua);
  field("free", snapshot.free());
  field("peak", snapshot.peak);
  field("voices", s.active());
  field("midi", s.messages);
  field("blocks", s.blocks);
  field("self", self);
  field("stack", snapshot.stack);
  field("contexts", snapshot.contexts);
  field("id", j.id);
  field("turns", j.turns);
  return 1;
}
int results(lua_State *L, int, lua_KContext) {
  return lua_gettop(L) - 1;
}
int doString(lua_State *L) {
  lua_settop(L, 1);
  auto code = str(L, 1);
  if (luaL_loadbufferx(L, code.data(), code.size(), "=string", "t") != LUA_OK) return lua_error(L);
  lua_callk(L, 0, LUA_MULTRET, 0, results);
  return lua_gettop(L) - 1;
}
int modules(lua_State *L) {
  auto &j = job(L);
  j.scratch = bindings();
  return push(L, j.scratch);
}
struct Module {
  const char *name;
  const luaL_Reg *ops;
};
const luaL_Reg core[] = {{"sleep", sleep},     {"time", timeNow}, {"panic", panic},
                         {"modules", modules}, {"stats", stats},  {nullptr, nullptr}};
const luaL_Reg luaOps[] = {
    {"compile", compile}, {"hex", hex}, {"unhex", unhex}, {"doString", doString}, {nullptr, nullptr}};
const luaL_Reg synthOps[] = {{"note", note}, {"wave", loadWave}, {"pattern", sequence}, {"delay", delay},
                             {"get", get},   {"set", set},       {nullptr, nullptr}};
const luaL_Reg dspOps[] = {{"patch", patch}, {"patches", patchList}, {"parameters", parameters},
                           {"get", get},     {"set", set},           {nullptr, nullptr}};
const luaL_Reg bufferOps[] = {{"read", readBuffer}, {"write", writeBuffer}, {nullptr, nullptr}};
const luaL_Reg cfgOps[] = {
    {"set", record}, {"get", retrieve}, {"export", image}, {"install", install}, {nullptr, nullptr}};
const luaL_Reg fileOps[] = {{"list", listFiles},
                            {"read", readFile},
                            {"write", putFile},
                            {"remove", removeFile},
                            {nullptr, nullptr}};
const luaL_Reg uartOps[] = {
    {"mode", uartMode}, {"read", uartRead}, {"write", uartWrite}, {nullptr, nullptr}};
const luaL_Reg midiOps[] = {{"send", midi}, {"route", route}, {nullptr, nullptr}};
const luaL_Reg ioOps[] = {{"print", print}, {nullptr, nullptr}};
const Module registry[] = {
    {"", core},         {"lua", luaOps}, {"synth", synthOps}, {"dsp", dspOps},   {"buffer", bufferOps},
    {"config", cfgOps}, {"fs", fileOps}, {"uart", uartOps},   {"midi", midiOps}, {"stdio", ioOps}};
int initialize(lua_State *L) {
  static const luaL_Reg libs[] = {{"_G", luaopen_base},
                                  {"string", luaopen_string},
                                  {"math", luaopen_math},
                                  {"table", luaopen_table},
                                  {"utf8", luaopen_utf8}};
  for (auto &lib : libs) {
    luaL_requiref(L, lib.name, lib.func, 1);
    lua_pop(L, 1);
  }
  for (auto name :
       {"dofile", "loadfile", "load", "collectgarbage", "setmetatable", "getmetatable", "warn"}) {
    lua_pushnil(L);
    lua_setglobal(L, name);
  }
  lua_pushcfunction(L, print);
  lua_setglobal(L, "print");
  installPack(L);
  lua_newtable(L);
  for (auto &m : registry) {
    if (*m.name) lua_newtable(L);
    luaL_setfuncs(L, m.ops, 0);
    if (*m.name) lua_setfield(L, -2, m.name);
  }
#if MM_R69
  recording::install(L);
#endif
#if MM_R93
  routing::mount(L);
#endif
  lua_setglobal(L, "mm");
  return 0;
}
int thread(lua_State *L) {
  lua_newthread(L);
  return 1;
}
void finish(Job &j, bool ok) {
  auto &s = *j.station;
  if (ok && j.staged) {
    if (j.staged->valid()) {
      s.synth.live = std::move(*j.staged);
      j.print("boot applied\n");
    } else {
      j.print("ERR invalid boot configuration\n");
      ok = false;
    }
  }
  if (!ok) {
    s.errors++;
    if (j.staged) j.print("boot discarded\n");
  }
  s.completed++;
  if (j.mode == Mode::Shell) {
    j.co = nullptr;
    lua_settop(j.state, 0);
    j.wake = 0;
    s.ports[j.port].touched = s.now;
  } else
    j.mode = Mode::Closed; // Station releases the slot after Lua has returned.
}
} // namespace
std::string bindings() {
  std::string list;
  for (auto &m : registry)
    for (auto p = m.ops; p->name; p++) {
      list += "mm.";
      if (*m.name) {
        list += m.name;
        list += '.';
      }
      list += p->name;
      list += '\n';
    }
  return list;
}
bool Job::open() {
  return openWith(initialize);
}
bool Job::openWith(int (*initializeJob)(lua_State *)) {
  return onStack(*station, [&]() {
    station->openMask |= 1u << id;
    state = lua_newstate(allocate, this);
    if (!state) {
      station->openMask &= ~(1u << id);
      return false;
    }
    *static_cast<Job **>(lua_getextraspace(state)) = this;
    lua_pushcfunction(state, initializeJob);
    return lua_pcall(state, 0, 0, 0) == LUA_OK;
  });
}
Job::~Job() {
  if (state)
    onStack(*station, [&]() {
      lua_close(state);
      station->lastPeak = peak;
      station->openMask &= ~(1u << id);
      return true;
    });
  if (station) station->synth.memory.contexts -= sizeof(Job) + (staged ? sizeof(Settings) : 0);
}
bool Job::load(View code, bool multiline) {
  return onStack(*station, [&]() {
    lua_settop(state, 0);
    lua_pushcfunction(state, thread);
    if (lua_pcall(state, 0, 1, 0) != LUA_OK) {
      print("ERR cannot create execution thread\n");
      finish(*this, false);
      return false;
    }
    co = lua_tothread(state, -1);
    instructions = 0;
    wake = 0;
    int status = LUA_ERRSYNTAX;
#if MM_R69
    if (multiline) {
      std::string expression = "return ";
      expression += code;
      status = luaL_loadbufferx(co, expression.data(), expression.size(), name.c_str(), "t");
      if (status == LUA_ERRSYNTAX) lua_pop(co, 1);
    }
#endif
    if (status == LUA_ERRSYNTAX)
      status = luaL_loadbufferx(co, code.empty() ? "" : code.data(), code.size(), name.c_str(), "t");
    if (status != LUA_OK) {
      const char *raw = lua_tostring(co, -1);
      View msg = raw ? raw : "compile error";
      if (multiline && status == LUA_ERRSYNTAX && msg.ends_with("<eof>")) {
        station->ports[port].pending = code;
        co = nullptr;
        lua_settop(state, 0);
        print("... \n");
        return true;
      }
      print("ERR ");
      print(msg);
      print("\n");
      finish(*this, false);
      return false;
    }
    lua_sethook(co, timeslice, LUA_MASKCOUNT, std::clamp(station->limits.slice, 1u, 50000u));
    return true;
  });
}
void Job::resume() {
  onStack(*station, [&]() {
    ++turns;
    int results = 0;
    int rc = lua_resume(co, nullptr, 0, &results);
    if (rc == LUA_YIELD) {
      if (instructions < station->limits.maxInstructions) return true;
      print("ERR instruction limit\n");
      finish(*this, false);
      return false;
    }
#if MM_R69
    if (rc == LUA_OK && results && mode == Mode::Shell) {
      if (!lua_checkstack(co, 1)) {
        print("ERR result stack full\n");
        finish(*this, false);
        return false;
      }
      lua_pushcfunction(co, mm::print);
      lua_insert(co, 1);
      rc = lua_pcall(co, results, 0, 0);
    }
#endif
    if (rc != LUA_OK) {
      print("ERR ");
      print(lua_type(co, -1) == LUA_TSTRING ? lua_tostring(co, -1) : "Lua error");
      print("\n");
    }
    finish(*this, rc == LUA_OK);
    return true;
  });
}
} // namespace mm
