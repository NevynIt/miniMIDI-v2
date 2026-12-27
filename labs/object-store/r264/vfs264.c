#include "vfs264.h"
#include <stddef.h>
_Static_assert(ST_VERSION == 1 && AQ_VERSION == 1 && AQ_DEPTH == 4, "R238 v1");
/* R161 portable section-name rules, bounded even for missing terminators. */
static unsigned valid(const char *p) {
  if (!p)
    return 0;
  unsigned run = 0;
  for (unsigned i = 0; i < VF_NAME; i++) {
    char c = p[i];
    if (!c)
      return run ? i : 0;
    if (c == '/') {
      if (!run)
        return 0;
      run = 0;
      continue;
    }
    if (!(('A' <= c && c <= 'Z') || ('a' <= c && c <= 'z') ||
          ('0' <= c && c <= '9') || c == '-' || c == '_' || (c == '.' && run)))
      return 0;
    run++;
  }
  return 0;
}
static unsigned lookup(vf_volume *v, const char *name, unsigned n) {
  for (unsigned i = 0; i < v->count; i++) {
    unsigned k = 0;
    while (k <= n && name[k] == v->objects[i].name[k])
      ++k;
    if (k > n)
      return i;
  }
  return VF_MAX;
}
static bool online(vf_volume *v) {
  return v && v->hal && v->hal->online && v->session == v->hal->session;
}
bool vf_init(vf_volume *v, st_store *h) {
  if (!v || !h || !h->online)
    return false;
  *v = (vf_volume){.hal = h, .session = h->session};
  return true;
}
bool vf_define(vf_volume *v, const char *name, uint32_t base, uint32_t cap,
               uint32_t len, bool pair, unsigned active) {
  unsigned n = valid(name);
  if (!online(v) || !n || v->count == VF_MAX || active > (unsigned)pair ||
      !cap || len > cap || base > v->hal->size ||
      cap > ((v->hal->size - base) >> (unsigned)pair) ||
      lookup(v, name, n) != VF_MAX)
    return false;
  for (unsigned i = 0; i < v->count; i++) {
    vf_object *o = &v->objects[i];
    if (base < o->base + o->capacity * (1u + o->paired) &&
        o->base < base + cap * (1u + pair))
      return false;
  }
  vf_object *o = &v->objects[v->count++];
  for (unsigned i = 0; i <= n; i++)
    o->name[i] = name[i];
  o->base = base;
  o->capacity = cap;
  o->length = len;
  o->revision = 1;
  o->paired = pair;
  o->active = active;
  return true;
}
static vf_slot *slot(vf_volume *v, vf_handle h) {
  if (!v || h.slot >= VF_MAX || h.session != v->session)
    return NULL;
  vf_slot *s = &v->handles[h.slot];
  return s->live && s->generation == h.generation ? s : NULL;
}
vf_status vf_open(vf_volume *v, const char *name, uint32_t target,
                  vf_handle *out) {
  if (!online(v))
    return VF_OFFLINE;
  unsigned n = valid(name);
  if (!n || !out)
    return VF_INVALID;
  unsigned index = lookup(v, name, n);
  if (index == VF_MAX)
    return VF_MISSING;
  vf_object *o = &v->objects[index];
  if (target > o->capacity)
    return VF_RANGE;
  if (target && (!o->paired || !v->hal->writable || v->hal->write_error ||
                 o->revision == UINT32_MAX))
    return VF_DENIED;
  unsigned bank = o->active ^ (target != 0), free = VF_MAX;
  for (unsigned i = 0; i < VF_MAX; i++) {
    vf_slot *s = &v->handles[i];
    if (!s->live) {
      if (free == VF_MAX && s->generation != UINT32_MAX)
        free = i;
    } else if (target && s->index == index && s->bank == bank)
      return VF_BUSY;
  }
  if (free == VF_MAX)
    return VF_BUSY;
  vf_slot *s = &v->handles[free];
  s->generation++;
  s->index = index;
  s->bank = bank;
  s->length = target ? target : o->length;
  s->revision = o->revision + (target != 0);
  s->written = s->pending = 0;
  s->live = true;
  s->writer = target != 0;
  s->failed = false;
  *out = (vf_handle){free, s->generation, v->session};
  return VF_OK;
}
vf_status vf_close(vf_volume *v, vf_handle h) {
  vf_slot *s = slot(v, h);
  if (!s)
    return VF_STALE;
  if (s->pending)
    return VF_BUSY;
  s->live = false;
  return VF_OK;
}
vf_status vf_stat(vf_volume *v, vf_handle h, vf_extent *r) {
  vf_slot *s = slot(v, h);
  return vf_range(v, h, 0, s ? s->length : 0, r);
}
vf_status vf_range(vf_volume *v, vf_handle h, uint32_t off, uint32_t len,
                   vf_extent *r) {
  if (!r)
    return VF_INVALID;
  r->offset = r->length = r->revision = 0;
  vf_slot *s = slot(v, h);
  if (!s)
    return VF_STALE;
  if (!online(v))
    return VF_OFFLINE;
  if (off > s->length || len > s->length - off)
    return VF_RANGE;
  vf_object *o = &v->objects[s->index];
  *r = (vf_extent){o->base + o->capacity * s->bank + off, len, s->revision};
  return VF_OK;
}
static vf_status submit(vf_volume *v, vf_handle h, uint32_t off,
                        unsigned char *p, uint32_t cap, uint32_t n,
                        vf_ticket *ticket, st_op op) {
  vf_extent r;
  vf_status status = vf_range(v, h, off, n, &r);
  if (status != VF_OK)
    return status;
  if (!ticket)
    return VF_INVALID;
  vf_slot *s = &v->handles[h.slot];
  if (s->writer != (op != ST_READ) || s->failed)
    return VF_DENIED;
  if (s->writer && s->pending)
    return VF_BUSY;
  if (op == ST_WRITE && off != s->written)
    return VF_RANGE;
  if (op == ST_FLUSH && s->written != s->length)
    return VF_RANGE;
  if (op != ST_FLUSH && (!n || n > ST_LIMIT || cap < n || !p))
    return VF_INVALID;
  aq_token t;
  aq_status a = op == ST_FLUSH ? st_flush(v->hal, &t)
                               : st_submit(v->hal, op, r.offset, p, cap, n, &t);
  if (a != AQ_ACCEPTED)
    return a == AQ_BUSY ? VF_BUSY : VF_INVALID;
  v->jobs[t.slot] = (vf_job){t.generation, h.slot, op, off, n};
  s->pending++;
  *ticket = (vf_ticket){t, v->session};
  return VF_ACCEPTED;
}
vf_status vf_read(vf_volume *v, vf_handle h, uint32_t off, unsigned char *p,
                  uint32_t cap, uint32_t n, vf_ticket *t) {
  return submit(v, h, off, p, cap, n, t, ST_READ);
}
vf_status vf_write(vf_volume *v, vf_handle h, uint32_t off, unsigned char *p,
                   uint32_t cap, uint32_t n, vf_ticket *t) {
  return submit(v, h, off, p, cap, n, t, ST_WRITE);
}
vf_status vf_replace(vf_volume *v, vf_handle h, vf_ticket *t) {
  return submit(v, h, 0, NULL, 0, 0, t, ST_FLUSH);
}
static vf_job *job(vf_volume *v, vf_ticket t) {
  if (!v || v->session != t.session || t.token.slot >= AQ_DEPTH ||
      !t.token.generation)
    return NULL;
  vf_job *j = &v->jobs[t.token.slot];
  return j->generation == t.token.generation ? j : NULL;
}
vf_status vf_cancel(vf_volume *v, vf_ticket t) {
  return job(v, t) && st_cancel(v->hal, t.token) == AQ_ACCEPTED ? VF_OK
                                                                : VF_STALE;
}
vf_status vf_collect(vf_volume *v, vf_ticket t, aq_range *r) {
  if (!r)
    return VF_INVALID;
  r->session = r->offset = r->length = 0;
  r->data = NULL;
  vf_job *j = job(v, t);
  if (!j)
    return VF_STALE;
  aq_range got;
  aq_status a = st_poll(v->hal, t.token, &got);
  if (a == AQ_BUSY)
    return VF_BUSY;
  if (st_retire(v->hal, t.token) != AQ_ACCEPTED)
    return VF_STALE;
  j->generation = 0;
  vf_slot *s = &v->handles[j->owner];
  --s->pending;
  vf_object *o = &v->objects[s->index];
  if (!online(v) || a != AQ_READY || got.session != v->session ||
      got.length != j->length ||
      (j->op != ST_FLUSH &&
       got.offset != o->base + s->bank * o->capacity + j->offset)) {
    if (s->writer)
      s->failed = true;
    return !online(v)          ? VF_OFFLINE
           : a == AQ_CANCELLED ? VF_CANCELLED
                               : VF_FAILED;
  }
  if (j->op == ST_WRITE)
    s->written += j->length;
  if (j->op == ST_FLUSH) {
    o->length = s->length;
    o->revision = s->revision;
    o->active = s->bank;
    s->writer = false;
  }
  *r = got;
  r->offset = j->offset;
  return VF_READY;
}
