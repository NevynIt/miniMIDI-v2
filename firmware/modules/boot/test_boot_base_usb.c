#include "boot_base_usb.h"
#include "mm1_router_instance.h"
#include "mm1_session_instance.h"

#include <stdio.h>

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
    unsigned gate_calls;
    mm1_addr gate_addr;
    bool gate_enable;
    bool gate_result;
    unsigned usb_calls;
    bool usb_result;
    mm1_state state_at_usb;
    mm_boot_state reentry_at_usb;
} fixture;

static bool gate(void *ctx, mm1_addr addr, bool enable)
{
    fixture *f = ctx;
    ++f->gate_calls;
    f->gate_addr = addr;
    f->gate_enable = enable;
    return f->gate_result = mm1_router_gate(&f->router, addr, enable);
}

static mm1_send sink(void *ctx, mm1_handle dst, mm1_note note)
{
    (void)ctx;
    (void)dst;
    (void)note;
    return MM1_OFFLINE;
}

static bool start_usb(void *ctx)
{
    fixture *f = ctx;
    ++f->usb_calls;
    f->state_at_usb = mm1_session_read(&f->session);
    f->reentry_at_usb = mm_boot_start_base_usb(&f->boot, NULL);
    return f->usb_result;
}

static mm_boot_usb_profile base_main(fixture *f)
{
    return (mm_boot_usb_profile) {
        .router = &f->router,
        .session = &f->session,
        .sink = { NULL, sink },
        .rule = { { MM1_BASE, MM1_MAIN }, { MM1_BASE, MM1_MUSIC_RX },
                  { MM1_BASE, MM1_MUSIC_TX }, 12 },
        .gate = { f, gate },
        .usb_ctx = f,
        .start_usb = start_usb
    };
}

static bool main_state(mm1_state state, uint32_t intent, uint32_t rev, bool enabled)
{
    return state.addr.node == MM1_BASE && state.addr.route == MM1_MAIN &&
           state.intent == intent && state.rev == rev && state.enabled == enabled;
}

static int check_started(bool usb_ok)
{
    fixture f = { .usb_result = usb_ok };
    const mm_boot_usb_profile p = base_main(&f);
    const mm_boot_state expected = usb_ok ? MM_BOOT_READY : MM_BOOT_USB_FAILED;
    CHECK(mm_boot_start_base_usb(&f.boot, &p) == expected);
    CHECK(f.boot.state == expected);
    CHECK(f.gate_calls == 1 && f.gate_result && f.gate_enable);
    CHECK(f.gate_addr.node == MM1_BASE && f.gate_addr.route == MM1_MAIN);
    CHECK(f.usb_calls == 1 && f.reentry_at_usb == MM_BOOT_STARTING);
    CHECK(main_state(f.state_at_usb, 1, 1, true));

    f.usb_result = !usb_ok;
    CHECK(mm_boot_start_base_usb(&f.boot, &p) == expected);
    CHECK(f.boot.state == expected);
    CHECK(f.gate_calls == 1 && f.usb_calls == 1);
    CHECK(main_state(mm1_session_read(&f.session), 1, 1, true));
    return 0;
}

static int check_refused_gate(void)
{
    fixture f = { .usb_result = true };
    const mm_boot_usb_profile good = base_main(&f);
    mm_boot_usb_profile bad = good;
    bad.rule.addr.route = MM1_FIXTURE_ROUTE_B;

    CHECK(mm_boot_start_base_usb(&f.boot, &bad) == MM_BOOT_SETUP_FAILED);
    CHECK(f.boot.state == MM_BOOT_SETUP_FAILED);
    CHECK(f.gate_calls == 1 && !f.gate_result && f.gate_enable);
    CHECK(f.gate_addr.node == MM1_BASE && f.gate_addr.route == MM1_MAIN);
    CHECK(main_state(mm1_session_read(&f.session), 0, 0, false));
    CHECK(f.usb_calls == 0);

    CHECK(mm_boot_start_base_usb(&f.boot, &good) == MM_BOOT_SETUP_FAILED);
    CHECK(f.boot.state == MM_BOOT_SETUP_FAILED);
    CHECK(f.gate_calls == 1 && f.usb_calls == 0);
    CHECK(main_state(mm1_session_read(&f.session), 0, 0, false));
    return 0;
}

static int check_early_rejections(void)
{
    fixture invalid = {0};
    const mm_boot_usb_profile good = base_main(&invalid);
    mm_boot_usb_profile p = good;
    p.rule.dst = p.rule.src;
    CHECK(mm_boot_start_base_usb(&invalid.boot, &p) == MM_BOOT_SETUP_FAILED);
    CHECK(mm_boot_start_base_usb(&invalid.boot, &good) == MM_BOOT_SETUP_FAILED);
    CHECK(invalid.gate_calls == 0 && invalid.usb_calls == 0);

    fixture missing = {0};
    p = base_main(&missing);
    p.start_usb = NULL;
    CHECK(mm_boot_start_base_usb(&missing.boot, &p) == MM_BOOT_SETUP_FAILED);
    CHECK(missing.gate_calls == 0 && missing.usb_calls == 0);
    return 0;
}

int main(void)
{
    if (check_started(true) || check_started(false) ||
        check_refused_gate() || check_early_rejections())
        return 1;
    puts("PASS: Base USB Boot (real Router/Session; USB start stub)");
    return 0;
}
