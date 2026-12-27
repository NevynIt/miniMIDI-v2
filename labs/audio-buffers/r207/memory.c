#include "memory.h"
#include <stddef.h>
_Static_assert(FW_VERSION == 1 && FW_FRAMES == 32 && sizeof(mm_cell) == 64, "FW-T05 v1 PCM");

bool mm_init(mm_arena *a, mm_cell *p, uint32_t n) {
    if (!a || !p || ((uintptr_t)p & 63) || !n || (uint32_t)(SIZE_MAX / 64u) < n)
        return false;
    *a = (mm_arena){p, n, 0};
    return true;
}
static void clear(mm_cell *p) {
    for (unsigned s = 0; s < FW_FRAMES; s++)
        p->pcm[s] = 0;
}
mm_cell *mm_reserve(mm_arena *a, uint32_t n) {
    if (!a || !n || n > a->capacity - a->used)
        return NULL;
    mm_cell *p = a->base + a->used;
    a->used += n;
    for (uint32_t i = 0; i < n; i++)
        clear(p + i);
    return p;
}
bool mm_bind(mm_arena *a, mm_track *t, uint32_t n, uint32_t f, uint64_t b) {
    if (!t || f >= n || (n & (n - 1)))
        return false;
    mm_cell *p = mm_reserve(a, n);
    if (!p)
        return false;
    *t = (mm_track){p, n - 1, f, 0, b};
    return true;
}
// UINT32_MAX means exclusive, all other values count borrowed readers.
static bool take(mm_track *t, uint32_t from, uint32_t to) {
    return __atomic_compare_exchange_n(&t->gate, &from, to, true, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED);
}
bool mm_reader(mm_track *t, mm_read *r) {
    if (!t || !r || r->track)
        return false;
    uint32_t n = __atomic_load_n(&t->gate, __ATOMIC_RELAXED);
    if (n >= UINT32_MAX - 1 || !take(t, n, n + 1))
        return false;
    *r = (mm_read){t, t->block};
    return true;
}
void mm_release(mm_read *r) {
    mm_track *t = r->track;
    r->track = NULL;
    __atomic_fetch_sub(&t->gate, 1, __ATOMIC_RELEASE);
}
bool mm_writer(mm_track *t, mm_write *w) {
    if (!t || !w || w->track || !take(t, 0, UINT32_MAX))
        return false;
    *w = (mm_write){t, t->block};
    return true;
}
void mm_publish(mm_write *w) {
    mm_track *t = w->track;
    w->track = NULL;
    __atomic_store_n(&t->gate, 0, __ATOMIC_RELEASE);
}
static mm_cell *at(mm_track *t, uint64_t b, uint32_t d) { return t->base + (((uint32_t)b + d) & t->mask); }
const int16_t *mm_input(const mm_read *r, int32_t d) { return at(r->track, r->block, (uint32_t)d)->pcm; }
int16_t *mm_output(const mm_write *w, int32_t d) { return at(w->track, w->block, (uint32_t)d)->pcm; }
bool mm_advance(mm_track *t, uint64_t b) {
    mm_write w = {0};
    if (!mm_writer(t, &w))
        return false;
    bool ok = b >= w.block;
    if (ok) {
        uint64_t elapsed = b - w.block;
        uint32_t count = elapsed > t->mask ? t->mask + 1 : (uint32_t)elapsed;
        for (uint32_t i = 0; i < count; i++)
            clear(at(t, b, t->future - i));
        t->block = b;
    }
    mm_publish(&w);
    return ok;
}
