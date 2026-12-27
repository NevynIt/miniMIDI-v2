#include "memory.h"
#include "fixture.h"
#include <assert.h>
#include <stdio.h>
#include <pthread.h>
_Alignas(64) static mm_cell pool[66];

static void windows(void) {
    mm_arena a;
    mm_track t;
    assert(!mm_init(&a, (mm_cell *)((char *)pool + 2), 66));
    assert(mm_init(&a, pool, 66));
    assert(!mm_bind(&a, &t, 3, 1, 0) && !mm_bind(&a, &t, 8, 8, 0) && !mm_reserve(&a, 67) && !a.used);
    unsigned cases = 0;
    for (unsigned n = 1; n <= 64; n *= 2)
        for (unsigned f = 0; f < n; f++)
            for (unsigned skip = 0; skip <= n + 1; skip++) {
                uint64_t start = UINT32_MAX;
                assert(mm_init(&a, pool, n + 2));
                mm_cell *left = mm_reserve(&a, 1);
                assert(mm_bind(&a, &t, n, f, start));
                mm_cell *right = mm_reserve(&a, 1);
                assert(right && !mm_reserve(&a, 1));
                left->pcm[31] = 11;
                right->pcm[0] = 22;
                mm_write w = {0};
                assert(mm_writer(&t, &w));
                assert(mm_output(&w, -1) == mm_output(&w, (int)n - 1));
                for (unsigned i = 0; i < n; i++)
                    for (int s = 0; s < 32; s++) {
                        int16_t *p = mm_output(&w, (int)f - (int)i);
                        assert(!p[s]);
                        p[s] = 1 + i * 32 + s;
                    }
                mm_publish(&w);
                assert(!mm_advance(&t, start - 1) && mm_advance(&t, start + skip));
                mm_read r = {0};
                assert(mm_reader(&t, &r) && r.block == start + skip);
                for (unsigned i = 0; i < n; i++)
                    for (int s = 0; s < 32; s++)
                        assert(mm_input(&r, (int)f - (int)i)[s] == (i < skip ? 0 : 1 + (int)(i - skip) * 32 + s));
                mm_release(&r);
                assert(left->pcm[31] == 11 && right->pcm[0] == 22);
                cases++;
            }
    printf("PASS %u windows, every sample and both neighbours\n", cases);
}
static uint32_t pb(void *state, const fw_block *b) {
    mm_track *t = state;
    assert(mm_advance(t, b->clock.first / FW_FRAMES));
    mm_write w = {0}, other = {0};
    mm_read x = {0}, y = {0};
    assert(mm_writer(t, &w) && !mm_writer(t, &other) && !mm_reader(t, &x));
    if (b->count)
        mm_output(&w, 2)[0] = b->events[0].b;
    mm_publish(&w);
    assert(mm_reader(t, &x) && mm_reader(t, &y) && !mm_advance(t, 99));
    assert(mm_input(&x, 0) == mm_input(&y, 0));
    int copy = mm_input(&x, 0)[0];
    mm_release(&x);
    assert(!mm_writer(t, &other));
    mm_release(&y);
    if (w.block == 3) {
        assert(mm_writer(t, &other));
        assert(mm_output(&other, -1)[0] == 90);
        mm_output(&other, -1)[0] = -45;
        mm_publish(&other);
        assert(mm_reader(t, &x) && mm_input(&x, -1)[0] == -45);
        mm_release(&x);
    }
    return copy;
}
static uint32_t rr(void *s, const fw_clock *c) {
    (void)s;
    (void)c;
    return 0;
}
static uint32_t call(void *s, uint32_t v) {
    (void)s;
    return v;
}
static void *peer(void *arg) {
    mm_write w = {0};
    assert(mm_writer(arg, &w));
    mm_output(&w, 0)[31] = 123;
    mm_publish(&w);
    return NULL;
}
int main(void) {
    windows();
    mm_arena a;
    mm_track t, u;
    assert(mm_init(&a, pool, 66) && mm_bind(&a, &t, 8, 2, 0) && mm_bind(&a, &u, 8, 2, 0));
    mm_read r = {0};
    assert(mm_reader(&u, &r));
    fw_entries e = {FW_VERSION, pb, rr, call};
    fw_fixture f = {1, 48000, 0, 4, 1, {{31, {144, 60, 90}}}};
    fw_row out[4];
    assert(fw_run(&e, &t, &f, out) == FW_OK);
    assert(!out[0].pb && !out[1].pb && out[2].pb == 90 && !out[3].pb);
    pthread_t thread;
    assert(!pthread_create(&thread, NULL, peer, &t));
    assert(!pthread_join(thread, NULL));
    assert(r.block == 0 && !mm_input(&r, 0)[31]);
    mm_release(&r);
    assert(mm_reader(&t, &r) && mm_input(&r, 0)[31] == 123);
    mm_release(&r);
    puts("PASS R204 PB, exclusion, shared reads, history edit, independent peer progress");
}
