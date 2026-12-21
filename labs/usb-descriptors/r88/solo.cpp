#include "solo.hpp"
#include <climits>
#include <lua.hpp>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace r88 {
namespace {
Console& shell(lua_State* L) {
    return **static_cast<Console**>(lua_getextraspace(L));
}
void* allocate(void* context, void* p, size_t old, size_t n) {
    auto& c = *static_cast<Console*>(context);
    if (!p)
        old = 0;
    if (!n) {
        free(p);
        c.bytes -= old;
        return nullptr;
    }
    if (n > Console::limit - (c.bytes - old))
        return nullptr;
    auto* q = realloc(p, n);
    if (q) {
        c.bytes = c.bytes - old + n;
        c.peak = std::max(c.peak, c.bytes);
    }
    return q;
}
void append(lua_State* L, const char* s, size_t n) {
    auto& c = shell(L);
    auto& out = c.job->output;
    for (size_t i = 0; i < n && c.used + 1 < sizeof out; ++i) {
        auto ch = static_cast<unsigned char>(s[i]);
        out[c.used++] = ch >= 32 && ch < 127 ? char(ch) : ' ';
    }
    out[c.used] = 0;
}
int print(lua_State* L) {
    for (int i = 1; i <= lua_gettop(L); ++i) {
        if (shell(L).used)
            append(L, " ", 1);
        size_t n;
        auto s = luaL_tolstring(L, i, &n);
        append(L, s, n);
        lua_pop(L, 1);
    }
    return 0;
}
unsigned arg(lua_State* L, int i) {
    auto n = luaL_checkinteger(L, i);
    luaL_argcheck(L, n >= 0 && n <= 127, i, "use 0..127");
    return unsigned(n);
}
void edit(lua_State* L, Edit e) {
    auto& j = *shell(L).job;
    if (j.count == std::size(j.edits))
        luaL_error(L, "too many edits");
    j.edits[j.count++] = e;
}
int note(lua_State* L) {
    edit(L, {Edit::Note, uint8_t(arg(L, 1)), uint8_t(arg(L, 2))});
    return 0;
}
int level(lua_State* L) {
    if (lua_gettop(L)) {
        auto n = arg(L, 1);
        edit(L, {Edit::Level, uint8_t(n), 0});
        shell(L).level = n;
    }
    lua_pushinteger(L, shell(L).level);
    return 1;
}
int panic(lua_State* L) {
    edit(L, {Edit::Panic, 0, 0});
    return 0;
}
int status(lua_State* L) {
    auto& s = shell(L).job->before;
    lua_pushfstring(L, "solo level=%d rev=%d voices=%d frames=%d midi=%d", int(s.level), int(s.revision),
                    int(s.voices), int(s.frames), int(s.received));
    return 1;
}
int install(lua_State* L) {
    static const luaL_Reg api[] = {
        {"note", note}, {"level", level}, {"panic", panic}, {"status", status}, {nullptr, nullptr}};
    luaL_newlib(L, api);
    lua_setglobal(L, "mm");
    lua_pushcfunction(L, print);
    lua_setglobal(L, "print");
    return 0;
}
void timeout(lua_State* L, lua_Debug*) {
    luaL_error(L, "instruction limit");
}
int execute(lua_State* L) {
    auto& job = *shell(L).job;
    auto line = job.input;
    if (!strncmp(line, "lua ", 4))
        line += 4;
    if (luaL_loadbufferx(L, line, strlen(line), "solo", "t") != LUA_OK)
        return lua_error(L);
    lua_call(L, 0, LUA_MULTRET);
    return print(L);
}
} // namespace
void Console::close() {
    if (vm)
        lua_close(vm);
    vm = nullptr;
}
void Console::run(Work& work) {
    if (generation != work.generation)
        close();
    generation = work.generation;
    job = &work;
    level = work.before.level;
    work.count = used = 0;
    work.output[0] = 0;
    if (!vm) {
        vm = lua_newstate(allocate, this);
        if (vm) {
            *static_cast<Console**>(lua_getextraspace(vm)) = this;
            lua_pushcfunction(vm, install);
            if (lua_pcall(vm, 0, 0, 0) != LUA_OK)
                close();
        }
    }
    if (!vm) {
        strcpy(work.output, "ERR memory");
        return;
    }
    lua_sethook(vm, timeout, LUA_MASKCOUNT, 5000);
    lua_pushcfunction(vm, execute);
    if (lua_pcall(vm, 0, 0, 0) != LUA_OK) {
        work.count = 0;
        const char* err = lua_type(vm, -1) == LUA_TSTRING ? lua_tostring(vm, -1) : "Lua";
        snprintf(work.output, sizeof work.output, "ERR %.168s", err);
        for (char& c : work.output)
            if (c == '\r' || c == '\n')
                c = ' ';
        close();
    } else if (!used)
        strcpy(work.output, "OK");
}
void Work::apply(Player& player) const {
    for (unsigned i = 0; i < count; ++i) {
        auto e = edits[i];
        if (e.kind == Edit::Level)
            player.change(e.a);
        else if (e.kind == Edit::Panic)
            player.detach(true);
        else
            player.event({0, e.b ? dsp::Event::On : dsp::Event::Off, 2, 1, e.a, e.b});
    }
}
bool Solo::submit(const char* s) {
    if (stage.load() || !*s || strlen(s) >= sizeof job.input)
        return false;
    job.before = player.state;
    job.generation = generation.load();
    strcpy(job.input, s);
    stage = 1;
    return true;
}
void Solo::worker() {
    if (stage.load() == 1) {
        shell.run(job);
        stage = 2;
    } else if (shell.generation != generation.load())
        shell.close();
}
const char* Solo::collect() {
    if (stage.load() != 2)
        return nullptr;
    bool same = generation.load() == job.generation;
    if (same)
        job.apply(player);
    stage = 0;
    return same ? job.output : nullptr;
}
} // namespace r88
