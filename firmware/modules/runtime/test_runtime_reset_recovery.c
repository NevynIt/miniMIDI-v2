/* Host-only reset-recovery regression for the Runtime module (O001/T132).
 *
 * Subject: across the existing Boot1 reset/reinitialize boundary, a note that
 * was transformed and left held before the reset must not change how the same
 * channel and key behave afterwards. The reset is a host model of that
 * boundary (fresh zero-initialized Boot and peer storage, then the same
 * profile again). This is not production behavior, not a physical reconnect
 * or lifecycle claim, and not native timing evidence.
 *
 * Linked peers are the real Boot, Router and Session. The USB transport and
 * the two Runtime step adapters are host stubs; the joined fake-USB target
 * (runtime1_ready_trace) still owns the real Device/Router adapters and the
 * unchanged T006 nine-row oracle. No contract file is modified here.
 *
 * Runs:
 *   (none)      exit 0 when the clean reset recovers the routed path.
 *   --leak      exit 0 only when the oracle rejects retained Router state.
 *               The defect is injected after Boot's reinit, which calls
 *               mm1_router_init and would otherwise erase it.
 *   --leak-hold experiment, not a pass/fail test. Exit 0 when the oracle
 *               rejects a hold re-established on the fresh Router, exit 3
 *               (information result) when it accepts it, exit 1 on any other
 *               broken conjunct.
 */
#include "boot_base_usb.h"
#include "mm_runtime_base_usb.h"
#include "mm1_router_instance.h"
#include "mm1_session_instance.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

enum { ROW_CAPACITY = 8, GEN = 1 };
enum { LEAK_NONE, LEAK_INSTANCE, LEAK_HOLD };

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

typedef struct {
    mm_boot boot;
    mm1_router router;
    mm1_session session;
    unsigned rows;
    mm1_handle dst[ROW_CAPACITY];
    mm1_note note[ROW_CAPACITY];
    mm1_send result[ROW_CAPACITY];
    unsigned device_calls;
    unsigned router_calls;
} fixture;

static mm1_send sink(void *ctx, mm1_handle dst, mm1_note note)
{
    fixture *f = ctx;
    if (f->rows >= ROW_CAPACITY)
        return MM1_FULL;
    f->dst[f->rows] = dst;
    f->note[f->rows] = note;
    f->result[f->rows] = MM1_ACCEPTED;
    ++f->rows;
    return MM1_ACCEPTED;
}

static bool gate(void *ctx, mm1_addr addr, bool enable)
{
    fixture *f = ctx;
    return mm1_router_gate(&f->router, addr, enable);
}

static bool start_usb(void *ctx)
{
    (void)ctx;
    return true;
}

/* Runtime step adapters. Only "ran once on the recovered path" is observed
 * here; call order and the real adapters belong to the joined target. */
static void service_device(void *ctx)
{
    fixture *f = ctx;
    ++f->device_calls;
}

static void retry_router(void *ctx)
{
    fixture *f = ctx;
    ++f->router_calls;
    (void)mm1_router_retry(&f->router);
}

static mm_boot_usb_profile profile_of(fixture *f)
{
    return (mm_boot_usb_profile) {
        .router = &f->router,
        .session = &f->session,
        .sink = { f, sink },
        .rule = { { MM1_BASE, MM1_MAIN }, { MM1_BASE, MM1_MUSIC_RX },
                  { MM1_BASE, MM1_MUSIC_TX }, 12 },
        .gate = { f, gate },
        .usb_ctx = f,
        .start_usb = start_usb
    };
}

static mm1_handle handle_of(uint16_t port, uint32_t gen)
{
    mm1_handle h;
    h.id.board = MM1_BASE;
    h.id.port = port;
    h.gen = gen;
    return h;
}

static mm1_event note_on(uint32_t gen, uint64_t us, uint8_t key, uint8_t velocity)
{
    mm1_event e;
    e.src = handle_of(MM1_MUSIC_RX, gen);
    e.rx_us = us;
    e.note.status = 0x90;
    e.note.key = key;
    e.note.velocity = velocity;
    return e;
}

/* Same channel and key as the Note On above, closed as a Note Off. */
static mm1_event note_off(uint32_t gen, uint64_t us, uint8_t key)
{
    mm1_event e = note_on(gen, us, key, 0);
    e.note.status = 0x80;
    return e;
}

static bool row_is(const fixture *f, unsigned i, uint16_t port,
                   uint8_t status, uint8_t key, uint8_t velocity)
{
    return i < f->rows && f->dst[i].id.board == MM1_BASE &&
           f->dst[i].id.port == port && f->dst[i].gen == GEN &&
           f->result[i] == MM1_ACCEPTED && f->note[i].status == status &&
           f->note[i].key == key && f->note[i].velocity == velocity;
}

/* Device binds TX then RX before any ingress (slice1 contract). */
static bool bind_music(fixture *f)
{
    return mm1_router_attach(&f->router, handle_of(MM1_MUSIC_TX, GEN)) &&
           mm1_router_attach(&f->router, handle_of(MM1_MUSIC_RX, GEN));
}

static bool boot_ready(fixture *f)
{
    const mm_boot_usb_profile profile = profile_of(f);
    return mm_boot_start_base_usb(&f->boot, &profile) == MM_BOOT_READY;
}

/* Host model of the Boot1 reset/reinitialize boundary: Boot and both peers
 * start from zero-initialized storage, as boot_base_usb.h requires. */
static void model_reset(fixture *f)
{
    memset(&f->boot, 0, sizeof f->boot);
    memset(&f->router, 0, sizeof f->router);
    memset(&f->session, 0, sizeof f->session);
    f->rows = 0;
    f->device_calls = 0;
    f->router_calls = 0;
}

static int run(int leak)
{
    fixture f = {0};
    mm1_router retained = {0};

    CHECK(boot_ready(&f));
    CHECK(bind_music(&f));

    /* Leave a transformed note held: On key 60 reaches Music TX as key 72 and
     * no matching Off is sent before the reset. */
    CHECK(mm1_router_ingest(&f.router, note_on(GEN, 1, 60, 81)) == MM1_OK);
    CHECK(f.rows == 1 && row_is(&f, 0, MM1_MUSIC_TX, 0x90, 72, 81));

    if (leak == LEAK_INSTANCE)
        retained = f.router;

    model_reset(&f);
    CHECK(boot_ready(&f));

    /* Boot's reinit has run by now, so anything restored here really does
     * survive the modeled reset instead of being cleared by mm1_router_init. */
    if (leak == LEAK_INSTANCE)
        f.router = retained;

    /* The recovered runtime services the fresh route once, and no release
     * carried over from before the reset may reach the new binding. */
    mm_runtime_base_usb_step(f.boot.state, &f, service_device, retry_router);
    CHECK(f.device_calls == 1 && f.router_calls == 1);

    CHECK(bind_music(&f));

    /* Hold-only defect setup, through the public contract and with the fresh
     * bindings intact: the same hold is present again after the reset. Its
     * own delivery is setup, not part of the oracle below. */
    if (leak == LEAK_HOLD) {
        CHECK(mm1_router_ingest(&f.router, note_on(GEN, 1, 60, 81)) == MM1_OK);
        f.rows = 0;
    }

    CHECK(f.rows == 0);

    /* Same channel and key must be accepted again, transformed the same way,
     * and closed by its matched Off. */
    CHECK(mm1_router_ingest(&f.router, note_on(GEN, 2, 60, 90)) == MM1_OK);
    CHECK(f.rows == 1 && row_is(&f, 0, MM1_MUSIC_TX, 0x90, 72, 90));
    CHECK(mm1_router_ingest(&f.router, note_off(GEN, 3, 60)) == MM1_OK);
    CHECK(f.rows == 2 && row_is(&f, 1, MM1_MUSIC_TX, 0x80, 72, 0));
    return 0;
}

static void usage(const char *program)
{
    fprintf(stderr, "usage: %s [--leak | --leak-hold]\n", program);
}

int main(int argc, char **argv)
{
    int leak = LEAK_NONE;

    if (argc > 2) {
        usage(argv[0]);
        return 2;
    }
    if (argc == 2) {
        if (strcmp(argv[1], "--leak") == 0)
            leak = LEAK_INSTANCE;
        else if (strcmp(argv[1], "--leak-hold") == 0)
            leak = LEAK_HOLD;
        else {
            usage(argv[0]);
            return 2;
        }
    }

    if (leak == LEAK_NONE) {
        if (run(leak) != 0) {
            fputs("FAIL reset recovery on the routed path\n", stderr);
            return 1;
        }
        puts("PASS: reset recovery re-binds Music, re-routes the same channel/key (+12), closes the matched Off");
        return 0;
    }

    if (run(leak) != 0) {
        if (leak == LEAK_INSTANCE)
            puts("PASS: leak control rejects Router state retained across the modeled reset");
        else
            puts("PASS: hold-only leak detected; the oracle rejects the re-established hold");
        return 0;
    }

    if (leak == LEAK_INSTANCE) {
        fputs("FAIL leak control: the oracle accepted a reset that retained Router state\n", stderr);
        return 1;
    }
    puts("RESULT: hold-only leak not detected; a duplicate Note On on a held key is accepted and re-routed");
    return 3;
}
