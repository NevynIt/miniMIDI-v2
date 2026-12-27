#include "project273.h"
#include <stddef.h>
_Static_assert(VF_VERSION == 1 && ACTION_VERSION == 1 && ACTION_CAP == 8 &&
                   VF_NAME == 36,
               "L03 + L06 v1");
#define NAME "L08.slot"
#define MAGIC 0x5038304cu
#define SEAL 0x54494d43u
typedef unsigned char byte;
static uint32_t get(const byte *p) {
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 |
         (uint32_t)p[3] << 24;
}
static void put(byte *p, uint32_t x) {
  for (unsigned i = 0; i < 4; i++)
    p[i] = (byte)(x >> (8 * i));
}
// R161 IEEE CRC32, bitwise to avoid a flash lookup table.
static uint32_t update(uint32_t x, const byte *p, uint32_t n) {
  for (uint32_t i = 0; i < n; i++) {
    x ^= p[i];
    for (unsigned j = 0; j < 8; j++)
      x = (x >> 1) ^ ((0u - (x & 1)) & 0xedb88320u);
  }
  return x;
}
uint32_t l08_crc(const byte *p, uint32_t n) { return ~update(~0u, p, n); }
static void encode(l08_service *s) {
  l08_image *m = &s->image;
  byte *p = s->banks[1 - s->active];
  for (unsigned i = 0; i < L08_BANK; i++)
    p[i] = 0;
  put(p, MAGIC);
  put(p + 4, L08_VERSION);
  put(p + 8, s->generation + 1);
  put(p + 12, m->snapshot.revision);
  put(p + 16, m->snapshot.count);
  put(p + 20, m->count);
  for (unsigned i = 0; i < m->snapshot.count; i++) {
    put(p + 24 + i * 8, m->ids[i]);
    put(p + 28 + i * 8, m->snapshot.values[i]);
  }
  for (unsigned i = 0; i < m->count; i++) {
    byte *a = p + 88 + i * 48;
    l08_ref *r = &m->refs[i];
    put(a, r->kind);
    put(a + 4, r->length);
    put(a + 8, r->crc);
    for (unsigned j = 0; j < 36 && r->name[j]; j++)
      a[12 + j] = (byte)r->name[j];
  }
  put(p + 256, SEAL);
  put(p + 260, s->generation + 1);
  put(p + 312, l08_crc(p, 312));
  p[319] = 0xa5;
}
static bool sealed(const byte *p) {
  return !p[316] && !p[317] && !p[318] && p[319] == 0xa5 &&
         get(p + 256) == SEAL && get(p + 8) && get(p + 260) == get(p + 8) &&
         get(p + 312) == l08_crc(p, 312);
}
static bool refs_ok(const l08_ref *refs, uint32_t n) {
  if (n > L08_REFS || (!refs && n))
    return false;
  unsigned seen = 0;
  for (unsigned i = 0; i < n; i++) {
    const l08_ref *r = refs + i;
    if (!r->length || !r->name[0] || r->kind < 1 || r->kind > 3)
      return false;
    unsigned j = 0;
    while (j < 36 && r->name[j])
      ++j;
    unsigned k = 0;
    while (k < sizeof(NAME) && r->name[k] == NAME[k])
      k++;
    if (k == sizeof(NAME))
      return false;
    if (j == 36)
      return false;
    if (r->kind != L08_ASSET && (seen & (1u << r->kind)))
      return false;
    seen |= 1u << r->kind;
  }
  return !(seen & 8) || (seen & 4);
}
static bool decode(l08_service *s) {
  byte *p = s->banks[s->active];
  l08_image *m = &s->image;
  if (!sealed(p) || get(p + 8) != s->generation || get(p) != MAGIC ||
      get(p + 4) != L08_VERSION)
    return false;
  m->snapshot.revision = get(p + 12);
  m->snapshot.count = get(p + 16);
  m->count = get(p + 20);
  if (!m->snapshot.count || m->snapshot.count > ACTION_CAP ||
      m->count > L08_REFS)
    return false;
  for (unsigned i = 0; i < m->snapshot.count; i++) {
    m->ids[i] = get(p + 24 + i * 8);
    m->snapshot.values[i] = get(p + 28 + i * 8);
    if (!m->ids[i])
      return false;
    for (unsigned j = 0; j < i; j++)
      if (m->ids[i] == m->ids[j])
        return false;
  }
  for (unsigned i = 0; i < m->count; i++) {
    const byte *a = p + 88 + i * 48;
    l08_ref *r = &m->refs[i];
    r->kind = get(a);
    r->length = get(a + 4);
    r->crc = get(a + 8);
    for (unsigned j = 0; j < 36; j++)
      r->name[j] = (char)a[12 + j];
  }
  return refs_ok(m->refs, m->count);
}
static bool online(const l08_service *s) {
  return s->v->hal->online && s->v->session == s->v->hal->session;
}
bool l08_busy(const l08_service *s) {
  return s->phase >= L08_SCAN_A && s->phase <= L08_COMMIT;
}
bool l08_begin(l08_service *s, vf_volume *v, uint32_t base) {
  if (!s || !v || !v->hal || base > v->hal->size || 640 > v->hal->size - base)
    return false;
  *s = (l08_service){.v = v, .base = base, .phase = L08_SCAN_A};
  return online(s);
}
bool l08_recall(l08_service *s) {
  if (!s || !s->generation || !online(s) || l08_busy(s) || s->phase == L08_IO ||
      s->phase == L08_UNSUPPORTED)
    return false;
  s->saving = false;
  s->phase = L08_RECALL;
  s->index = 0;
  return true;
}
bool l08_save(l08_service *s, const action_hub *h, action_peer peer,
              const l08_ref *refs, uint32_t count) {
  if (!s || !online(s) || !h || s->generation == UINT32_MAX ||
      !(s->phase == L08_EMPTY || s->phase == L08_SAVED ||
        s->phase == L08_PREPARED) ||
      !s->v->hal->writable || !refs_ok(refs, count) ||
      !action_read(h, peer, &s->image.snapshot))
    return false;
  for (unsigned i = 0; i < s->image.snapshot.count; i++)
    s->image.ids[i] = h->registry[i].id;
  s->image.count = count;
  for (unsigned i = 0; i < count; i++)
    s->image.refs[i] = refs[i];
  s->saving = true;
  s->index = 0;
  s->phase = L08_CHECK;
  return true;
}
static void close_handle(l08_service *s) {
  if (s->opened) {
    vf_close(s->v, s->handle);
    s->opened = false;
  }
}
static l08_phase finish(l08_service *s, l08_phase result) {
  close_handle(s);
  return s->phase = result;
}
static bool open_obj(l08_service *s, const char *name, uint32_t n) {
  if (s->opened)
    return true;
  vf_status a = vf_open(s->v, name, n, &s->handle);
  if (a == VF_OK)
    s->opened = true;
  else if (a != VF_BUSY)
    finish(s, a == VF_MISSING ? L08_MISSING : L08_IO);
  return s->opened;
}
static bool raw(l08_service *s, st_op op, unsigned off, byte *p, unsigned n) {
  st_store *h = s->v->hal;
  if (!s->waiting) {
    aq_status a = op == ST_FLUSH
                      ? st_flush(h, &s->token)
                      : st_submit(h, op, s->base + off, p, n, n, &s->token);
    if (a == AQ_ACCEPTED)
      s->waiting = true;
    else if (a != AQ_BUSY)
      finish(s, L08_IO);
    return false;
  }
  st_step(h);
  aq_range r;
  aq_status a = st_poll(h, s->token, &r);
  if (a == AQ_BUSY)
    return false;
  s->waiting = false;
  if (st_retire(h, s->token) != AQ_ACCEPTED || a != AQ_READY || r.length != n) {
    finish(s, L08_IO);
    return false;
  }
  return true;
}
static bool transfer(l08_service *s, st_op op, unsigned off, byte *p,
                     unsigned n) {
  if (!s->waiting) {
    vf_status a = op == ST_FLUSH
                      ? vf_replace(s->v, s->handle, &s->ticket)
                      : (op == ST_READ ? vf_read : vf_write)(
                            s->v, s->handle, off, p, n, n, &s->ticket);
    if (a == VF_ACCEPTED)
      s->waiting = true;
    else if (a != VF_BUSY)
      finish(s, L08_IO);
    return false;
  }
  st_step(s->v->hal);
  aq_range r;
  vf_status a = vf_collect(s->v, s->ticket, &r);
  if (a == VF_BUSY)
    return false;
  s->waiting = false;
  if (a != VF_READY || r.length != n) {
    finish(s, L08_IO);
    return false;
  }
  return true;
}
static l08_phase select_bank(l08_service *s) {
  uint32_t gen[2] = {0};
  bool blank = true;
  for (unsigned i = 0; i < 2; i++) {
    byte *p = s->banks[i];
    for (unsigned j = 0; j < 320; j++)
      if (p[j])
        blank = false;
    if (sealed(p)) {
      if (get(p) != MAGIC || get(p + 4) != L08_VERSION)
        return finish(s, L08_UNSUPPORTED);
      gen[i] = get(p + 8);
    }
  }
  if (!blank && gen[0] == gen[1])
    return finish(s, L08_CORRUPT);
  s->active = gen[1] > gen[0];
  s->generation = gen[s->active];
  if (!vf_define(s->v, NAME, s->base, 320, 320, true, s->active))
    return finish(s, L08_IO);
  if (blank)
    return finish(s, L08_EMPTY);
  if (!decode(s))
    return finish(s, L08_CORRUPT);
  return s->phase = L08_CHECK;
}
l08_phase l08_step(l08_service *s) {
  if (!l08_busy(s))
    return s->phase;
  if (!s->waiting && !online(s))
    return finish(s, L08_IO);
  unsigned bank = 1 - s->active;
  switch (s->phase) {
  case L08_SCAN_A:
  case L08_SCAN_B: {
    unsigned i = s->phase == L08_SCAN_B;
    if (raw(s, ST_READ, 320 * i, s->banks[i], 320))
      s->phase = i ? L08_SELECT : L08_SCAN_B;
    break;
  }
  case L08_SELECT:
    return select_bank(s);
  case L08_RECALL:
    if (open_obj(s, NAME, 0) &&
        transfer(s, ST_READ, 0, s->banks[s->active], 320)) {
      close_handle(s);
      if (!decode(s))
        return finish(s, L08_CORRUPT);
      s->phase = L08_CHECK;
    }
    break;
  case L08_CHECK: {
    if (s->index == s->image.count) {
      if (!s->saving)
        return finish(s, L08_PREPARED);
      encode(s);
      s->phase = L08_RESERVE;
      break;
    }
    l08_ref *r = &s->image.refs[s->index];
    if (!open_obj(s, r->name, 0))
      break;
    vf_extent e;
    if (vf_stat(s->v, s->handle, &e) != VF_OK || e.length != r->length)
      return finish(s, L08_CHANGED);
    s->pos = 0;
    s->crc = ~0u;
    s->phase = L08_FETCH;
    break;
  }
  case L08_FETCH: {
    l08_ref *r = &s->image.refs[s->index];
    unsigned n = r->length - s->pos;
    if (n > 256)
      n = 256;
    if (transfer(s, ST_READ, s->pos, s->chunk, n)) {
      s->crc = update(s->crc, s->chunk, n);
      s->pos += n;
      if (s->pos == r->length) {
        if (~s->crc != r->crc)
          return finish(s, L08_CHANGED);
        close_handle(s);
        s->index++;
        s->phase = L08_CHECK;
      }
    }
    break;
  }
  case L08_RESERVE:
    if (open_obj(s, NAME, 320))
      s->phase = L08_INVALIDATE;
    break;
  case L08_INVALIDATE:
    if (raw(s, ST_WRITE, 320 * bank + 319, &s->zero, 1))
      s->phase = L08_BARRIER;
    break;
  case L08_BARRIER:
    if (raw(s, ST_FLUSH, 0, NULL, 0))
      s->phase = L08_BODY;
    break;
  case L08_BODY:
    if (transfer(s, ST_WRITE, 0, s->banks[bank], 256))
      s->phase = L08_SYNC;
    break;
  case L08_SYNC:
    if (raw(s, ST_FLUSH, 0, NULL, 0))
      s->phase = L08_SEAL;
    break;
  case L08_SEAL:
    if (transfer(s, ST_WRITE, 256, s->banks[bank] + 256, 64))
      s->phase = L08_COMMIT;
    break;
  case L08_COMMIT:
    if (transfer(s, ST_FLUSH, 0, NULL, 0)) {
      s->active = bank;
      s->generation++;
      return finish(s, L08_SAVED);
    }
    break;
  default:
    break;
  }
  return s->phase;
}
bool l08_prepare(const l08_service *s, action_hub *h, mm_arena *a,
                 uint32_t epoch, const action_spec *spec, uint32_t n) {
  if (!s || s->phase != L08_PREPARED || !online(s) || !spec ||
      n != s->image.snapshot.count)
    return false;
  action_spec initial[ACTION_CAP];
  for (unsigned i = 0; i < n; i++) {
    unsigned j = 0;
    while (j < n && spec[i].id != s->image.ids[j])
      j++;
    uint32_t actual;
    if (j == n || !spec[i].reduce ||
        !spec[i].reduce(spec[i].initial, s->image.snapshot.values[j],
                        &actual) ||
        actual != s->image.snapshot.values[j])
      return false;
    initial[i] = spec[i];
    initial[i].initial = actual;
  }
  return action_init(h, a, epoch, initial, n);
}
