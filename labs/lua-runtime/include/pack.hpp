#pragma once
#include <climits> // Newlib exposes LLONG_MAX to C++ through this header.
struct lua_State;
namespace mm {
int compile(lua_State *);
int hex(lua_State *);
int unhex(lua_State *);
void installPack(lua_State *);
} // namespace mm
