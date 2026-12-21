#include "surface.hpp"
#include <algorithm>
#include <cmath>
#include <new>
#if MM_LUA
#include <climits>
#include <lua.hpp>
#if MM_LEASE_STACK
#include "../pico/stack.hpp"
#endif
#endif
namespace atlas {
using namespace apc::map;
namespace {
constexpr Mapping defaults[] = {{Param::Gain, Param::Blend, {0, 12, 24, 36, 46, 60, 80, 100}},
                                {Param::Blend, Param::Feedback, {0, 16, 32, 48, 64, 80, 104, 127}}};
constexpr int nativeSteps[2][3] = {{1, 2, 4}, {1, 3, 6}};
#if MM_LUA
// A page has a private state and no C imports. No nested pcall, metatables,
// shell I/O, timer or raw instrument pointer. Jobs use the normal lease.
template <class F> bool control(mm::Station &s, F fn) {
#if MM_LEASE_STACK
  return mm::onStack(s, fn);
#else
  (void)s;
  return fn();
#endif
}
int empty(lua_State *) {
  return 0;
}
void limit(lua_State *L, lua_Debug *) {
  lua_pushlightuserdata(L, nullptr);
  lua_error(L);
}
struct Load {
  mm::View source;
  bool churn;
  Mapping map{};
};
int decode(lua_State *L) {
  auto *load = static_cast<Load *>(lua_touserdata(L, 1));
  if (luaL_loadbufferx(L, load->source.data(), load->source.size(), "surface", "t") != LUA_OK)
    return lua_error(L);
  lua_sethook(L, limit, LUA_MASKCOUNT, hookCount * 4);
  lua_pushboolean(L, load->churn);
  lua_call(L, 1, 1);
  luaL_checktype(L, 2, LUA_TTABLE);
  static const char *const keys[] = {"gain", "blend", "feedback", nullptr};
  lua_getfield(L, 2, "main");
  load->map.main = Param(luaL_checkoption(L, -1, nullptr, keys));
  lua_getfield(L, 2, "motion");
  load->map.motion = Param(luaL_checkoption(L, -1, nullptr, keys));
  lua_getfield(L, 2, "pads");
  luaL_checktype(L, -1, LUA_TTABLE);
  for (int i = 0; i < 8; i++) {
    lua_rawgeti(L, -1, i + 1);
    auto v = luaL_checkinteger(L, -1);
    if (v < 0 || v > 127) return luaL_error(L, "pad range");
    load->map.pads[i] = uint8_t(v);
    lua_pop(L, 1);
  }
  lua_getfield(L, 2, "turn");
  luaL_checktype(L, -1, LUA_TFUNCTION);
  return 1; // root the precompiled closure at stack index 1
}
Fault reason(lua_State *L, int rc, Fault fallback) {
  if (rc == LUA_ERRMEM) return Fault::Memory;
  if (lua_islightuserdata(L, -1)) return Fault::Limit;
  return fallback;
}
#endif
} // namespace
Surface::Surface(mm::Station &s) : station(s) {
  station.synth.controls = this;
  picker.page = 8;
  picker.previous = 9;
  for (unsigned i = 0; i < 2; i++)
    pages[i].map = defaults[i];
  for (int i = 0; i < 3; i++)
    prior[i] = get(Param(i));
}
void Surface::fail(Page &p, Fault f) {
  p.enabled = false;
  p.fault = f;
  ++p.failures;
  p.job.reset(); // after returning from all protected calls
}
bool Surface::install(unsigned index, Policy policy, mm::View src) {
  if (index >= 2) return false;
  auto &p = pages[index];
  p.enabled = false;
  p.job.reset();
  p.fault = Fault::None;
  if (policy == Policy::Native) {
    p.map = defaults[index];
    return true;
  }
#if MM_LUA
  if (src.empty()) src = mm::asset(sources[index]);
  if (src.empty() || src.size() > 2048) {
    fail(p, Fault::Install);
    return false;
  }
  auto &pool = station.synth.memory;
  if (pool.free() >= sizeof(mm::Job)) p.job.reset(new (std::nothrow) mm::Job);
  if (!p.job) {
    fail(p, Fault::Memory);
    return false;
  }
  auto &j = *p.job;
  j.station = &station;
  pool.contexts += sizeof(mm::Job);
  // Two private lease bits do not consume a foreground or background slot.
  static_assert(mm::nslots + 2 <= 8 * sizeof(station.openMask));
  j.id = mm::nslots + index;
  j.limit = pageBytes;
  if (!j.openWith(empty)) {
    fail(p, Fault::Memory);
    return false;
  }
  Load load{src, policy == Policy::Churn};
  Fault error = Fault::Install;
  if (!control(station, [&]() {
        auto L = j.state;
        lua_pushcfunction(L, decode);
        lua_pushlightuserdata(L, &load);
        int rc = lua_pcall(L, 1, 1, 0);
        lua_sethook(L, nullptr, 0, 0);
        if (rc != LUA_OK) error = reason(L, rc, error);
        return rc == LUA_OK;
      })) {
    fail(p, error);
    return false;
  }
  p.map = load.map;
  if (policy == Policy::Dormant) p.job.reset();
  p.enabled = policy == Policy::Live || policy == Policy::Churn;
  return true;
#else
  (void)src;
  return false;
#endif
}
bool Surface::configure(Policy policy) {
  return install(voice, policy) && install(space, policy);
}
int Surface::get(Param key) const {
  auto ptr = station.synth.live.parameter(names[int(key)]);
  return ptr ? int(std::lround(*ptr * 127)) : -1;
}
void Surface::refresh() {
  bool changed = false;
  for (int i = 0; i < 3; i++) {
    auto x = get(Param(i));
    changed |= x != prior[i];
    prior[i] = x;
  }
  if (changed) ++edits;
}
void Surface::write(Param key, int v) {
  auto &s = station.synth;
  if (s.live.set(names[int(key)], std::clamp(v, 0, 127) / 127.f)) s.prepare();
  refresh();
}
void Surface::turn(int delta) {
  auto &p = pages[current()];
  int now = get(p.map.motion);
  if (now < 0) return;
  int proposed = now + (delta > 0 ? 1 : -1) * nativeSteps[current()][std::abs(delta) - 1];
#if MM_LUA
  if (p.enabled && p.job) {
    ++p.calls;
    Fault error = Fault::Callback;
    if (!control(station, [&]() {
          auto L = p.job->state;
          lua_sethook(L, limit, LUA_MASKCOUNT, hookCount);
          lua_pushvalue(L, 1);
          lua_pushinteger(L, now);
          lua_pushinteger(L, delta);
          int rc = lua_pcall(L, 2, 1, 0);
          lua_sethook(L, nullptr, 0, 0);
          if (rc != LUA_OK) {
            error = reason(L, rc, error);
            return false;
          }
          auto value = lua_tointeger(L, -1);
          if (!lua_isinteger(L, -1) || value < -32768 || value > 32767) {
            error = Fault::Result;
            return false;
          }
          proposed = int(value);
          lua_pop(L, 1);
          return true;
        })) {
      fail(p, error);
      return; // the failed edit never becomes a light or a retry
    }
  }
#endif
  write(p.map.motion, proposed);
}
void Surface::release(int key) {
  if (!ringing[key]) return;
  station.synth.midi(1, 128, key, 0);
  ringing.reset(key);
  ++releases;
}
void Surface::panic() {
  station.panic();
}
void Surface::resume() {
  station.resumeInput();
}
void Surface::stopped(bool stop) {
  if (!stop) {
    if (muted) station.synth.live.count = count;
    muted = false;
    return;
  }
  if (!muted) count = station.synth.live.count;
  muted = true;
  ++panics;
  for (int i = 0; i < 128; i++)
    release(i);
  held.reset();
  buttons.reset();
  choosing.reset();
  pedal = false;
  picker.input(Input::Reset, 0, 0);
}
void Surface::midi(unsigned cable, int status, int data, int value, uint32_t ms) {
  if (cable > 1 || unsigned(data) > 127 || unsigned(value) > 127) return;
  bool note = status == 144 || status == 128, down = status == 144 && value;
  if (cable == 0) {
    if (muted) return;
    if (note) {
      picker.input(Input::Musical, 0, ms);
      held[data] = down;
      if (down) {
        release(data);
        ringing.set(data);
        ++starts;
        station.synth.midi(1, 144, data, value);
      } else if (!pedal)
        release(data);
    } else if (status == 176 && data == 64) {
      pedal = value >= 64;
      picker.input(Input::Pedal, pedal, ms);
      if (!pedal)
        for (int i = 0; i < 128; i++)
          if (!held[i]) release(i);
    } else if (status == 176) {
      if (data == 120 || data == 123)
        panic();
      else
        station.synth.midi(1, status, data, value);
      refresh();
    }
    return;
  }
  if (status == 176 && !picker.selecting && !muted) {
    int delta = value <= 63 ? value : value - 128;
    if (!delta || std::abs(delta) > 3) return;
    auto k = pages[current()].map.main;
    if (data == 48) write(k, get(k) + delta);
    if (data == 49) turn(delta);
    return;
  }
  if (!note || buttons[data] == down) return;
  buttons[data] = down;
  if (data == 98)
    picker.input(Input::Shift, down, ms);
  else if (data == 81 && down && picker.shift)
    panic();
  else if (data == 91 && down && picker.shift)
    resume();
  else if (!muted && data == 86)
    picker.input(Input::Select, down, ms);
  else if (!muted && data < 40) {
    if (down) {
      choosing[data] = picker.selecting;
      if (picker.selecting) {
        if (data == 24 || data == 25) picker.input(Input::PadDown, data, ms);
      } else if (data < 8) {
        auto &map = pages[current()].map;
        write(map.main, map.pads[data]);
      }
    } else if (choosing[data]) {
      choosing.reset(data);
      if (picker.input(Input::PadUp, data, ms) & Chosen) ++switches;
    }
  }
}
Feedback Surface::feedback() const {
  Feedback f;
  f.page = current();
  f.revision = edits;
  f.choosing = picker.selecting;
  f.stopped = muted;
  f.sustained = pedal;
  f.keys = ringing.count();
  for (int i = 0; i < 3; i++)
    f.value[i] = get(Param(i));
  auto &map = pages[current()].map;
  for (int i = 0; i < 8; i++)
    if (map.pads[i] == f.value[int(map.main)]) f.lamp = i;
  return f;
}
} // namespace atlas
