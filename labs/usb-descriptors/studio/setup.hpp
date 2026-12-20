#pragma once
#include "live.hpp"
#include <climits>
#include <lua.hpp>
#include <cstdlib>
#include <algorithm>
#include <string_view>

// R07. A short-lived, library-free Lua state prepares a plan. The only
// externally visible change on success is made later, by sessions.cpp.
namespace studio::setup {
struct Catalog {
    const char *score, *instrument, *effect, *source, *target;
};
constexpr Catalog catalog[] = {
    {"light.sqc", "Band", "Echo", "pan", "Sweep"},
    {"glass.sqc", "Glass", "Echo", "minor", "Harmony"},
    {"train.sqc", "Band", "Echo", "scene", "patterns"},
    {"ferry.sqc", "Band", "Echo", "scene", "routes"},
    {"tide.sqc", "Band", "Echo", "brightness", "colour"},
    {"afterglow.sqc", "Orbit", "Velvet", "triangle", "filter74"},
};
struct Plan {
    Recipe result;
    unsigned possible = 63;
    bool instrument, effect, bound, delay, wired, loaded, armed;
};
static Plan plan;
static const char* text;
static size_t live, peak, limit;

static void* allocate(void*, void* ptr, size_t old, size_t bytes) {
    if (!ptr)
        old = 0;
    if (!bytes) {
        free(ptr);
        live -= old;
        return nullptr;
    }
    if (bytes > limit - (live - old))
        return nullptr;
    auto* out = realloc(ptr, bytes);
    if (out) {
        live = live - old + bytes;
        if (live > peak)
            peak = live;
    }
    return out;
}
static std::string_view word(lua_State* L, int i) {
    size_t n;
    auto p = luaL_checklstring(L, i, &n);
    return {p, n};
}
enum Call { Instrument, Effect, Bind, Wire, Load, Roots, Tempo, Start };
static int choose(lua_State* L) {
    auto op = Call(lua_tointeger(L, lua_upvalueindex(1)));
    if (plan.armed)
        return luaL_error(L, "start must be last");
    if (op == Start) {
        if (!plan.loaded || !plan.instrument || !plan.effect || !plan.wired || !plan.bound ||
            (plan.result.cover == 5 && !plan.delay))
            return luaL_error(L, "incomplete setup");
        plan.armed = true;
        return 0;
    }
    if (op == Roots) {
        if (lua_gettop(L) != 8)
            return luaL_error(L, "eight roots");
        plan.possible &= 1u << 4;
        for (int i = 0; i < 8; i++) {
            auto k = luaL_checkinteger(L, i + 1);
            if (k < 12 || k > 100)
                return luaL_error(L, "invalid root");
            plan.result.roots[i] = k;
        }
    } else if (op == Tempo) {
        auto bpm = luaL_checkinteger(L, 1);
        if (bpm < 20 || bpm > 300)
            return luaL_error(L, "invalid tempo");
        plan.result.bpm = bpm;
    } else {
        auto a = word(L, 1);
        if (op == Wire) {
            auto b = word(L, 2);
            if (a != "keys2" || (b != "direct" && b != "chord"))
                return luaL_error(L, "unknown cable");
            plan.result.chord = b == "chord";
            plan.wired = true;
        } else if (op == Bind && a == "triangle" && word(L, 2) == "delay") {
            plan.delay = true;
            plan.possible &= 1u << 5;
        } else {
            for (unsigned i = 0; i < std::size(catalog); i++) {
                auto& c = catalog[i];
                bool match = false;
                switch (op) {
                case Instrument:
                    plan.instrument = true;
                    match = a == c.instrument;
                    break;
                case Effect:
                    plan.effect = true;
                    match = a == c.effect;
                    break;
                case Bind:
                    plan.bound = true;
                    match = a == c.source && word(L, 2) == c.target;
                    break;
                default:
                    return luaL_error(L, "unknown command");
                case Load:
                    match = a == c.score;
                    if (match) {
                        plan.loaded = true;
                        plan.result.cover = i;
                    }
                    break;
                }
                if (!match)
                    plan.possible &= ~(1u << i);
            }
        }
    }
    return plan.possible ? 0 : luaL_error(L, "unknown or incompatible asset");
}
static int expose(lua_State* L) {
    constexpr const char* names[] = {"instrument", "effect", "bind",  "wire",
                                     "load",       "roots",  "tempo", "start"};
    lua_newtable(L);
    lua_newtable(L);
    for (unsigned i = 0; i < std::size(names); i++) {
        lua_pushinteger(L, i);
        lua_pushcclosure(L, choose, 1);
        lua_setfield(L, -2, names[i]);
    }
    lua_setfield(L, -2, "project");
    lua_setglobal(L, "mm");
    return 0;
}
static bool execute() {
    live = peak = 0;
    // Share the existing 64 KiB allowance with the 24 KiB leased stack
    // and any console or legacy job still alive during preflight.
    auto occupied = duet::luaBytes();
    if (occupied >= 40 * 1024)
        return false;
    limit = std::min<unsigned>(32 * 1024, 40 * 1024 - occupied);
    lua_State* L = lua_newstate(allocate, nullptr);
    if (!L)
        return false;
    lua_pushcfunction(L, expose);
    lua_sethook(
        L, [](lua_State* s, lua_Debug*) { luaL_error(s, "setup budget"); }, LUA_MASKCOUNT, 20000);
    bool ok = lua_pcall(L, 0, 0, 0) == LUA_OK &&
              luaL_loadbufferx(L, text, strlen(text), "setup", "t") == LUA_OK &&
              lua_pcall(L, 0, 0, 0) == LUA_OK && plan.armed;
    lua_close(L);
    return ok && live == 0;
}
static bool compile(const char* code, Recipe& out) {
    plan = {};
    text = code;
    if (!runBig(execute))
        return false;
    out = plan.result;
    setupPeak = peak;
    ++setupCount;
    return true;
}
} // namespace studio::setup
