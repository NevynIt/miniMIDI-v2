#include "support.hpp"
#include <cassert>
#include <cstdio>
extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}
using namespace cue;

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

void rehearsal() {
  Endpoint<ByteStream> endpoint(17);
  auto session = endpoint.attach();
  ui::Peer peer(endpoint);
  Changes state(Beat{});
  Offline engine;
  engine.init(script);
  Task<Offline> task(engine);
  constexpr calls::Bound<&Task<Offline>::rr> unqualified{
      11, calls::Path::service, 1, 0};
  assert(!prepare(task, unqualified, 100, 500));
  Click click;
  assert(task.rr() == Result::idle);
  unsigned yields = 0;
  while (task.phase() == Phase::ready) {
    assert(++yields < 1000);
    assert(task.offline() == Result::ok);
    click.applied = state.read();
    assert(click.block(yields - 1) == Result::ok &&
           click.output.sample[0] == 8192);
    assert(state.read().get() == 1);
  }
  assert(yields > 2 && task.phase() == Phase::waiting &&
         engine.mail.request == 3);
  assert(task.offline() == Result::idle);
  assert(state.submit(peer, session, 1, 0, engine.mail.request) ==
         ui::Result::queued);
  assert(state.read().get() == 1);
  assert(click.block(yields) == Result::ok && click.output.sample[0] == 8192);
  auto r = state.step<apply>();
  click.applied = state.read();
  assert(click.block(yields + 1) == Result::ok &&
         click.output.sample[0] == 1024);
  assert(click.block(1500) == Result::ok && click.output.sample[0] == 8192);
  assert(r.result == ui::Result::applied && state.read().get() == 3);
  auto wrong = r;
  ++wrong.source.generation;
  assert(!engine.mail.accept(wrong, session, 1, state));
  assert(engine.mail.accept(r, session, 1, state) && task.wake() &&
         !task.wake());
  for (unsigned i = 0; i < 8 && task.phase() == Phase::ready; ++i)
    assert(task.offline() == Result::ok);
  assert(task.phase() == Phase::done && engine.answer == 3);
  assert(task.freeze() && endpoint.detach(session));
  assert(task.take() == &engine && !task.take());
  engine.close();
  Offline bad;
  bad.init("return cue(9)");
  Task<Offline> error(bad);
  assert(error.offline() == Result::fault && error.phase() == Phase::failed);
  assert(error.offline() == Result::idle && state.read().get() == 3);
  assert(error.freeze() && error.take() == &bad);
  bad.close();
  std::printf("cue=3 turns=%u task=%zu beat=%zu mail=%zu\n", yields,
              sizeof task, sizeof(Beat), sizeof(Mail));
}

void model() {
  using Job = Task<Expiry>;
  Expiry probe;
  Job job(probe);
  constexpr calls::Bound<&Job::rr> cost{11, calls::Path::service, 1, 500};
  assert(!prepare(job, cost, 500, 500) && !prepare(job, cost, 100, 499));
  assert(prepare(job, cost, 100, 500) && !job.take());
  const timing::Entry rr[] = {timing::Entry::bind<&Job::rr>(job, cost.cycles)};
  Click click;
  const timing::Entry pb[] = {timing::Entry::bind<&Click::block>(click, 500)};
  const timing::Plan plan[] = {
      {150000000, 48000, 500, 500, 10000, 5000, pb, rr}};
  timing::Core cores[1];
  assert(timing::Core::prepare(cores, plan));
  for (unsigned b = 0; b < 2; ++b) {
    probe.elapsed = 0;
    click.output = {};
    auto report =
        cores[0].tick(b, [&]() noexcept -> Cycles { return probe.elapsed; });
    assert(click.output.sample[0] == 8192);
    assert(report.turn == rr && report.rr == Result::ok && !report.rrOver);
    if (!b)
      assert(job.phase() == Phase::ready && probe.position == 4);
  }
  assert(job.phase() == Phase::done && probe.position == 7);
  assert(job.freeze());
  const timing::Plan off[] = {{150000000, 48000, 0, 0, 10000, 5000, {}, {}}};
  assert(timing::Core::prepare(cores, off, 2));
  assert(job.take() == &probe);
}
int main() {
  rehearsal();
  model();
}
