// Offline adapter for the validated Reed fixture. No drivers, clock or sound
// device.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "instrument.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <lua.hpp>
#include <vector>

extern "C" bool restore(unsigned, unsigned, unsigned, unsigned);
extern "C" unsigned value(unsigned);
static samples::Instrument &reed() {
  // Resolve Ember after native operator initialization, as in R46.
  static samples::Instrument player;
  return player;
}
static std::vector<uint8_t> asset(const char *path) {
  std::ifstream f(path, std::ios::binary);
  assert(f.good());
  return {std::istreambuf_iterator<char>(f), {}};
}
static std::vector<uint8_t> indexBytes, sound;
static unsigned applied;
static int instrument(lua_State *L) {
  assert(!strcmp(luaL_checkstring(L, 1), "REED.MMI"));
  indexBytes = asset("REED.MMI");
  auto &p = reed();
  assert(p.load(indexBytes.data(), indexBytes.size()));
  assert(p.index.head->files == 1 && p.index.head->programs == 1 &&
         p.index.programs[0].program == 0);
  auto &file = p.index.files[0];
  assert(!strcmp(p.index.text(file.name), "Keys/Reed.sf2"));
  sound = asset("Keys/Reed.sf2");
  assert(file.size == sound.size() &&
         ~samples::update(~0u, sound.data(), sound.size()) == file.crc);
  p.limit = 6;
  p.streamKBps = 800;
  return 0;
}
static int effect(lua_State *L) {
  assert(!strcmp(luaL_checkstring(L, 1), "EMBER.DVM"));
  const auto image = asset("EMBER.DVM");
  for (auto &fx : reed().fx) {
    auto d = dsp::load(image.data(), image.size());
    assert(d && fx.load(std::move(d.program)));
  }
  reed().wet = true;
  return 0;
}
static int get(lua_State *L) {
  const char *names[] = {"heat", "tone", "level", nullptr};
  lua_pushinteger(L, value(luaL_checkoption(L, 1, nullptr, names)));
  return 1;
}
static int cc(lua_State *L) {
  const int c = luaL_checkinteger(L, 1), v = luaL_checkinteger(L, 2);
  unsigned i = c == 74 ? 0 : c == 71 ? 1 : c == 7 ? 2 : 3;
  assert(i < 3 && value(i) == unsigned(v));
  applied |= 1u << i;
  reed().midi(176, c, v);
  return 0;
}
int main(int argc, char **argv) {
  assert(argc == 5 &&
         restore(atoi(argv[1]), atoi(argv[2]), atoi(argv[3]), atoi(argv[4])));
  using clock = std::chrono::steady_clock;
  const auto start = clock::now();
  auto script = asset("setup.lua");
  lua_State *L = luaL_newstate();
  assert(L);
  const luaL_Reg api[] = {{"instrument", instrument},
                          {"effect", effect},
                          {"cc", cc},
                          {"get", get},
                          {nullptr, nullptr}};
  lua_newtable(L);
  luaL_newlib(L, api);
  lua_setfield(L, -2, "project");
  lua_setglobal(L, "mm");
  lua_sethook(
      L, [](lua_State *l, lua_Debug *) { luaL_error(l, "setup budget"); },
      LUA_MASKCOUNT, 20000);
  assert(luaL_loadbufferx(L, reinterpret_cast<const char *>(script.data()),
                          script.size(), "Reed", "t") == LUA_OK);
  assert(lua_pcall(L, 0, 0, 0) == LUA_OK && applied == 7);
  lua_close(L);
  const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
                           clock::now() - start)
                           .count();
  fprintf(stderr, "%lld\n", (long long)elapsed);
  auto &p = reed();
  unsigned at, status, a, b;
  auto next = [&] { return scanf("%u%u%u%u", &at, &status, &a, &b) == 4; };
  bool more = next();
  for (unsigned f = 0; f < 184320; f += 64) {
    while (more && at == f) {
      p.midi(status, a, b);
      more = next();
    }
    for (int i = 0; p.request(); ++i) {
      auto q = p.cache.request;
      assert(i < 64 && q.file == 0 && q.offset + q.size <= sound.size());
      assert(p.cache.supply(sound.data() + q.offset, q.size));
    }
    p.tick();
    assert(memcmp(p.left, p.right, sizeof p.left) == 0);
    assert(fwrite(p.left, 1, sizeof p.left, stdout) == sizeof p.left);
  }
  const auto &s = p.stats;
  assert(!more && !p.active() && s.attacks == 8 && !s.starved && !s.steals &&
         !s.missing && !s.clipped && !s.dropped);
}
