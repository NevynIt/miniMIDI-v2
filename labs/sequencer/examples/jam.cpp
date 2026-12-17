// Optional integration test. Only this executable links to Lua and Prism.
#include "dsp/rack.hpp"
#include "lua.hpp"
#include "mini/sequencer.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <vector>

using namespace mini;
namespace {
std::vector<Output> block;
Sequencer music({nullptr, [](void *, const Output &o) { block.push_back(o); }});
void require(bool ok, const char *message) {
  if (!ok) {
    std::cerr << message << "\n";
    std::exit(1);
  }
}
int accepted(lua_State *l, Result r) {
  if (!r) return luaL_error(l, "sequencer refused this operation");
  lua_pushinteger(l, r.id);
  return 1;
}
int arg(lua_State *l, int i, int max) {
  auto v = luaL_checkinteger(l, i);
  luaL_argcheck(l, v > 0 && v <= max, i, "out of range");
  return int(v);
}
Target dest(lua_State *l) {
  return {arg(l, 1, tracks) - 1, arg(l, 2, slots) - 1};
}
void install() {
  lua_State *l = luaL_newstate();
  require(l, "cannot create Lua state");
  luaL_requiref(l, "_G", luaopen_base, 1);
  lua_pop(l, 1);
  const luaL_Reg api[] = {
      {"tempo", [](lua_State *l) { return accepted(l, music.tempo(arg(l, 1, 300000))); }},
      {"steps",
       [](lua_State *l) {
         Pattern p;
         p.length = arg(l, 3, 1024) * step;
         return accepted(l, music.pattern(dest(l), p));
       }},
      {"note",
       [](lua_State *l) {
         Event e{(arg(l, 3, 1024) - 1) * step, arg(l, 6, maxLength),
                 Midi::note(arg(l, 4, 127), arg(l, 5, 127), 0, 1)};
         return accepted(l, music.add(dest(l), e));
       }},
      {"launch",
       [](lua_State *l) {
         return accepted(l, music.request({Op::Launch, dest(l), When::NextBar}));
       }},
      {nullptr, nullptr}};
  luaL_newlib(l, api);
  lua_pushinteger(l, step);
  lua_setfield(l, -2, "step");
  lua_setglobal(l, "seq");
  if (luaL_dofile(l, "examples/atlas.lua")) require(false, lua_tostring(l, -1));
  lua_close(l);
}
} // namespace
int main() {
  dsp::Rack rack;
  std::ifstream src("../dsp-vm/examples/prism.rack");
  std::string text{std::istreambuf_iterator<char>(src), {}};
  require(!text.empty() && rack.add(text), "cannot load Prism");
  music.play();
  install();
  require(music.pending() == 1 && music.rows() == 28 && !music.stats().emitted, "script handoff");
  music.advance(115200); // Pick-up bar, no Lua state exists.
  constexpr Frame start = 115200, phrase = 230400;
  constexpr Target reply{1, 0};
  Pattern p;
  p.length = 2 * bar;
  require(bool(music.pattern(reply, p)), "prepare recording lane");
  require(bool(music.request({Op::Launch, reply})) && bool(music.overdub(reply.track)), "arm");
  // Record this live input on the first lap. No implicit through. Play it on lap two.
  const int pitches[] = {77, 76, 76, 74, 74, 72, 72, 71},
            velocities[] = {95, 92, 100, 88, 99, 97, 93, 86};
  std::vector<InputEvent> input;
  for (int i = 0; i < 8; i++) {
    Frame f = start + i * 28800 + (i == 1 ? 576 : 0);
    input.push_back({f, Input::Record, Midi::note(pitches[i], velocities[i], 0, 2)});
    input.push_back({f + 21600, Input::Record, Midi::note(pitches[i], 0, 0, 2)});
  }
  std::ofstream audio("build/prism.f32", std::ios::binary);
  std::ifstream score("fixtures/atlas-prism.csv");
  std::string line;
  std::getline(score, line);
  unsigned next = 0, n = 0;
  for (Frame base = start; base < start + 3 * phrase; base += 64) {
    if (base == start + phrase) music.endTake();
    if (base == start + 2 * phrase) require(bool(music.undo(reply)), "undo from native client");
    unsigned first = next;
    while (next < input.size() && input[next].frame < base + 64)
      ++next;
    block.clear();
    require(bool(music.process(base + 64, input.data() + first, next - first)), "input");
    // This score joins two independent lanes. Where they tie, the reference places
    // releases first, then lane 1, then lane 2. Order within each lane is unchanged.
    for (size_t i = 1; i < block.size(); i++) {
      auto &a = block[i - 1], &b = block[i];
      if (a.frame == b.frame && a.track != b.track && a.midi.on() && b.midi.off()) std::swap(a, b);
    }
    std::vector<dsp::Event> events;
    for (const auto &o : block) {
      auto m = o.midi;
      char expected[96];
      std::snprintf(expected, sizeof expected, "%llu,%s,%d,1,%d,%d",
                    (unsigned long long)(o.frame - start), m.on() ? "on" : "off", m.source, m.a, m.b);
      require(bool(std::getline(score, line)) && line == expected, expected);
      events.push_back({int(o.frame - base), m.on() ? dsp::Event::On : dsp::Event::Off, m.source,
                        (m.status & 15) + 1, m.a, m.b});
      ++n;
    }
    require(rack.begin(64, nullptr, events) && rack.run(), "Prism render");
    for (int i = 0; i < 64; i++) {
      float sample = rack.output(0, i);
      audio.write(reinterpret_cast<char *>(&sample), sizeof sample);
    }
  }
  require(n == 184 && music.voices() == 0 && music.passes() == 0 && audio.good(), "end state");
  for (auto &instrument : rack.instruments)
    require(instrument.held.empty(), "held key in Prism");
  std::cout << "Lua closed before launch. C++ recorded and undid the reply. Prism received all " << n
            << " reference events.\n";
}
