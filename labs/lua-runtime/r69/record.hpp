#pragma once
#include "mini/performance.hpp"
#include <climits>
#include <lua.hpp>
#include <string>
namespace recording {
extern mini::Sequencer song;
using Owner = mini::Performance<8>;
Owner &owner();
void install(lua_State *);
} // namespace recording
