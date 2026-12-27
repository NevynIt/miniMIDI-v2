#include "console261.h"
#include "lauxlib.h"
#include "lua.h"
#include <stdio.h>
#include <stdlib.h>
_Static_assert(MC_VERSION == 1 && AQ_VERSION == 1 && ACTION_VERSION == 1 && LUA_VERSION_NUM == 504,
               "versions");
static void *limited(void *ud, void *p, size_t old, size_t n) {
  i11_console *c = ud;
  if (!p) old = 0;
  if (!n) {
    free(p);
    c->used -= old;
    return NULL;
  }
  if (n > I11_HEAP - (c->used - old)) return NULL;
  void *q = realloc(p, n);
  if (!q && n <= old) q = p;
  if (q) {
    c->used = c->used - old + n;
    if (c->used > c->peak) c->peak = c->used;
  }
  return q;
}
static i11_console *owner(lua_State *L) {
  void *ud;
  lua_getallocf(L, &ud);
  return ud;
}
static void slice(lua_State *L, lua_Debug *d) {
  (void)d;
  lua_yield(L, 0);
}
static int refuse(lua_State *L) {
  owner(L)->fault = I_DENIED;
  return luaL_error(L, "unavailable");
}
static int resume_send(lua_State *L, int status, lua_KContext ctx) {
  (void)status;
  (void)ctx;
  i11_console *c = owner(L);
  lua_pushinteger(L, c->actual);
  return 1;
}
static int send_value(lua_State *L) {
  i11_console *c = owner(L);
  action_state s;
  lua_Integer v = luaL_checkinteger(L, 1);
  if (v < 0 || v > 127 || c->sequence == UINT32_MAX || !action_read(c->hub, c->peer, &s))
    return refuse(L);
  c->request = (action_request){c->peer, c->sequence + 1, s.revision, 1, (uint32_t)v};
  action_status r = action_submit(c->hub, c->request);
  if (r != L03_QUEUED) {
    c->fault = r == L03_BUSY ? I_BUSY : I_ERROR;
    return luaL_error(L, "queue");
  }
  c->sequence++;
  c->pending = true;
  return lua_yieldk(L, 0, 0, resume_send);
}
static int setup(lua_State *L) {
  lua_pushcfunction(L, send_value);
  lua_setglobal(L, "send");
  lua_pushcfunction(L, refuse);
  lua_setglobal(L, "slow");
  return 0;
}
static void unload(i11_console *c) {
  if (c->vm) lua_close(c->vm);
  c->vm = NULL;
  c->pending = false;
}
bool i11_attach(i11_console *c, mc_link *l, mc_session s, action_hub *h, action_peer p) {
  action_state state;
  if (!c || c->link || !l || !s.id || !s.generation || l->session.id != s.id ||
      l->session.generation != s.generation || !action_read(h, p, &state) || h->registry[0].id != 1)
    return false;
  *c = (i11_console){.link = l, .session = s, .hub = h, .peer = p};
  return true;
}
void i11_detach(i11_console *c) {
  if (!c || !c->link) return;
  action_disconnect(c->hub, c->peer);
  unload(c);
  c->link = NULL;
  c->reply.size = 0;
}
bool i11_feedback(i11_console *c, const action_result *r) {
  if (!c || !c->pending || !r) return false;
  action_request a = c->request, b = r->request;
  if (a.sequence != b.sequence || a.expected != b.expected || a.value != b.value || a.id != b.id ||
      a.peer.client != b.peer.client || a.peer.ticket != b.peer.ticket || a.peer.epoch != b.peer.epoch)
    return false;
  if (r->status < L03_APPLIED || r->status == L03_BUSY || r->status >= L03_ERROR) return false;
  c->pending = false;
  if (r->status == L03_APPLIED || r->status == L03_UNCHANGED) {
    c->actual = r->state.values[0];
  } else
    c->fault = I_STALE;
  return true;
}
static i11_status finish(i11_console *c, i11_status s) {
  const char *msg = s == I_LIMIT    ? "LIMIT"
                    : s == I_MEMORY ? "MEMORY"
                    : s == I_DENIED ? "DENIED"
                    : s == I_BUSY   ? "BUSY"
                    : s == I_STALE  ? "STALE"
                                    : "ERROR";
  char *out = (char *)c->reply.data;
  if (s == I_DONE && lua_isinteger(c->vm, -1))
    c->reply.size = snprintf(out, MC_BYTES, "OK %lld\n", (long long)lua_tointeger(c->vm, -1));
  else
    c->reply.size = snprintf(out, MC_BYTES, "%s\n", s == I_DONE ? "OK" : msg);
  unload(c);
  return s;
}
i11_status i11_step(i11_console *c, bool performance) {
  if (performance) return I_PERFORMANCE;
  if (!c || !c->link) return I_STALE;
  if (c->link->session.id != c->session.id || c->link->session.generation != c->session.generation) {
    i11_detach(c);
    return I_STALE;
  }
  if (c->reply.size) {
    mc_result r = mc_put_bytes(c->link, c->session, MC_TX, &c->reply);
    if (r != MC_OK) return r == MC_BUSY ? I_TX_BUSY : I_STALE;
    c->reply.size = 0;
    return I_SENT;
  }
  if (!c->vm) {
    mc_frame f;
    mc_result r = mc_get_bytes(c->link, c->session, MC_RX, &f);
    if (r != MC_OK) return r == MC_EMPTY ? I_IDLE : I_STALE;
    c->turns = c->peak = 0;
    c->fault = I_IDLE;
    lua_State *L = c->vm = lua_newstate(limited, c);
    if (!L) return finish(c, I_MEMORY);
    lua_gc(L, LUA_GCSTOP);
    lua_pushcfunction(L, setup);
    int rc = lua_pcall(L, 0, 0, 0);
    if (rc == LUA_OK) rc = luaL_loadbufferx(L, (const char *)f.data, f.size, "rx", "t");
    if (rc != LUA_OK) return finish(c, rc == LUA_ERRMEM ? I_MEMORY : I_ERROR);
    lua_sethook(L, slice, LUA_MASKCOUNT, I11_COUNT);
    return I_LOADED;
  }
  if (c->pending) return I_WAIT;
  if (c->fault) return finish(c, c->fault);
  if (c->turns >= I11_TURNS) return finish(c, I_LIMIT);
  int n = 0;
  c->turns++;
  int rc = lua_resume(c->vm, NULL, 0, &n);
  if (rc == LUA_YIELD) {
    if (c->pending) return I_WAIT;
    return c->turns >= I11_TURNS ? finish(c, I_LIMIT) : I_SLICE;
  }
  return finish(c, c->fault ? c->fault : rc == LUA_OK ? I_DONE : rc == LUA_ERRMEM ? I_MEMORY : I_ERROR);
}
