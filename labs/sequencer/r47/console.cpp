// R47 checks a small proposed Lua binding against the real C++ owner.
// Only fixed test expressions enter this in-memory terminal. No device I/O.
#include "night.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <lua.hpp>
#include <string>
using namespace mini;
static Sequencer song;
static CueTrack controls;
static night::Deck &performance() {
  static night::Deck owner(song, night::musical);
  return owner;
}

static const char *name(RecordStart start) {
  return start == RecordStart::Play ? "play" : "firstNote";
}
static const char *status(Result r) {
  return r ? "applied" : r.status == Status::Busy ? "busy" : "invalid";
}
static int recordStart(lua_State *L) {
  auto s = performance().read().settings;
  const char *reply = "read";
  if (lua_gettop(L)) {
    const char *modes[] = {"play", "firstNote", nullptr};
    if (lua_gettop(L) != 1) return luaL_error(L, "one mode");
    s.start = RecordStart(luaL_checkoption(L, 1, nullptr, modes));
    reply = status(performance().configure(s));
  }
  const auto a = performance().read();
  lua_pushstring(L, reply);
  lua_pushstring(L, name(a.settings.start));
  lua_pushinteger(L, a.revision);
  return 3;
}

struct Studio {
  lua_State *L = luaL_newstate();
  std::string partial;
  Studio() {
    assert(L);
    lua_newtable(L);
    lua_newtable(L);
    lua_pushcfunction(L, recordStart);
    lua_setfield(L, -2, "recordStart");
    lua_setfield(L, -2, "seq");
    lua_setglobal(L, "mm");
  }
  ~Studio() { lua_close(L); }
  void send(const char *chunk, const char *expect) {
    partial += chunk;
    if (partial.back() != '\n') {
      assert(!expect);
      return;
    }
    assert(!luaL_loadstring(L, partial.c_str()));
    assert(!lua_pcall(L, 0, 3, 0));
    const auto a = performance().read();
    assert(!std::strcmp(expect, lua_tostring(L, 1)));
    assert(!std::strcmp(name(a.settings.start), lua_tostring(L, 2)));
    assert(a.revision == lua_tointeger(L, 3));
    lua_settop(L, 0);
    partial.clear();
  }
};

static void log(const char *event, const char *status, RecordStart saved) {
  const auto a = performance().read();
  std::printf("{\"event\":\"%s\",\"status\":\"%s\",\"recordStart\":\"%s\",\"revision\":%u,"
              "\"armedTrack\":%d,\"recordingTrack\":%d,\"frame\":%llu,\"saved\":\"%s\"}\n",
              event, status, name(a.settings.start), a.revision, a.armed.track, a.transport.recorder,
              (unsigned long long)a.transport.frame, name(saved));
}
int main() {
  assert(night::load(song, controls));
  auto saved = performance().read().settings;
  {
    Studio studio;
    studio.send("return mm.seq.recordStart()\n", "read");
    log("Studio connected", "read", saved.start);
    studio.send("return mm.seq.recordStart('first", nullptr);
    assert(performance().read().revision == 0);
    log("partial line discarded at disconnect", "incomplete", saved.start);
  }
  auto apc = saved;
  apc.start = RecordStart::FirstNote;
  assert(performance().configure(apc));
  log("APC without Studio", "applied", saved.start);
  {
    Studio studio;
    studio.send("return mm.seq.recordStart()\n", "read");
    log("Studio reconnected", "read", saved.start);
    studio.send("return mm.seq.recordStart('pl", nullptr);
    assert(performance().read().revision == 1);
    studio.send("ay')\n", "applied");
    assert(performance().read().settings.start == RecordStart::Play);
    log("Studio write visible to APC", "applied", saved.start);
    assert(performance().record(3));
    log("APC armed Play", "applied", saved.start);
    assert(performance().play());
    song.advance(11520);
    assert(performance().input(Midi::note(50, 74)));
    studio.send("return mm.seq.recordStart('firstNote')\n", "busy");
    assert(performance().read().revision == 2 && performance().read().transport.recorder == 3);
    log("Studio change during take", "busy", saved.start);
    performance().stop();
    studio.send("return mm.seq.recordStart('firstNote')\n", "applied");
    assert(performance().read().revision == 3 && saved.start == RecordStart::Play);
    log("Studio retry after Stop", "applied", saved.start);
  }
  saved = performance().read().settings;
  log("explicit Save to performance", "saved", saved.start);
  Sequencer cold;
  CueTrack restored;
  assert(night::load(cold, restored));
  Performance<64> recalled(cold, night::musical);
  assert(recalled.configure(saved));
  auto a = recalled.read();
  assert(a.settings.start == RecordStart::FirstNote && a.armed.track == none && !a.transport.playing);
  std::puts(
      "{\"event\":\"cold recall\",\"recordStart\":\"firstNote\",\"armed\":false,\"running\":false}");
}
