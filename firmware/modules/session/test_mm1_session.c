#include "mm1_session_instance.h"

#include <stdio.h>

typedef struct {
    const mm1_session *session;
    unsigned calls;
    bool accept;
    mm1_addr addr;
    bool enable;
    mm1_state before;
} gate_probe;

static bool apply(void *ctx, mm1_addr addr, bool enable)
{
    gate_probe *probe = ctx;
    ++probe->calls;
    probe->addr = addr;
    probe->enable = enable;
    probe->before = mm1_session_read(probe->session);
    return probe->accept;
}

static bool main_addr(mm1_addr addr)
{
    return addr.node == MM1_BASE && addr.route == MM1_MAIN;
}

static bool state_is(mm1_state s, uint32_t intent, uint32_t rev, bool enabled)
{
    return main_addr(s.addr) && s.intent == intent && s.rev == rev &&
           s.enabled == enabled;
}

static bool result_is(mm1_result r, mm1_edit_code code, uint32_t request,
                      uint32_t intent, uint32_t rev, bool enabled)
{
    return r.code == code && r.request_intent == request &&
           state_is(r.committed, intent, rev, enabled);
}

#define CHECK(expression) do { \
    if (!(expression)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression); \
        return 1; \
    } \
} while (0)

int main(void)
{
    mm1_session session;
    gate_probe probe = {.session = &session, .accept = true};
    mm1_gate gate = {&probe, apply};
    const mm1_addr main_route = {MM1_BASE, MM1_MAIN};
    const mm1_edit a = {main_route, 1, 0, true};
    const mm1_edit stale = {main_route, 2, 0, false};
    const mm1_edit b = {main_route, 2, 1, false};
    mm1_session_init(&session, gate);
    mm1_state initial = mm1_session_read(&session);
    CHECK(state_is(initial, 0, 0, false));

    mm1_result applied = mm1_session_edit(&session, a);
    CHECK(result_is(applied, MM1_APPLIED, 1, 1, 1, true));
    CHECK(probe.calls == 1 && main_addr(probe.addr) && probe.enable);
    CHECK(state_is(probe.before, 0, 0, false));
    CHECK(state_is(initial, 0, 0, false));
    applied.committed.enabled = false;
    CHECK(!applied.committed.enabled);
    CHECK(state_is(mm1_session_read(&session), 1, 1, true));

    CHECK(result_is(mm1_session_edit(&session, (mm1_edit){{2, MM1_MAIN}, 1, 0, true}),
                    MM1_BAD_ADDR, 1, 1, 1, true));
    CHECK(result_is(mm1_session_edit(&session, (mm1_edit){{MM1_BASE, 2}, 3, 1, true}),
                    MM1_BAD_ADDR, 3, 1, 1, true));
    CHECK(result_is(mm1_session_edit(&session, (mm1_edit){main_route, 0, 1, false}),
                    MM1_BAD_INTENT, 0, 1, 1, true));
    CHECK(result_is(mm1_session_edit(&session, (mm1_edit){main_route, 1, 0, false}),
                    MM1_BAD_INTENT, 1, 1, 1, true));
    CHECK(result_is(mm1_session_edit(&session, (mm1_edit){main_route, 1, 1, true}),
                    MM1_BAD_INTENT, 1, 1, 1, true));
    CHECK(result_is(mm1_session_edit(&session, stale), MM1_CONFLICT, 2, 1, 1, true));
    CHECK(result_is(mm1_session_edit(&session, a), MM1_APPLIED, 1, 1, 1, true));
    CHECK(probe.calls == 1);

    probe.accept = false;
    CHECK(result_is(mm1_session_edit(&session, b), MM1_GATE_REFUSED, 2, 1, 1, true));
    CHECK(probe.calls == 2 && !probe.enable && state_is(probe.before, 1, 1, true));
    CHECK(state_is(mm1_session_read(&session), 1, 1, true));
    CHECK(result_is(mm1_session_edit(&session, a), MM1_APPLIED, 1, 1, 1, true));
    CHECK(probe.calls == 2);

    probe.accept = true;
    CHECK(result_is(mm1_session_edit(&session, b), MM1_APPLIED, 2, 2, 2, false));
    CHECK(probe.calls == 3 && !probe.enable && state_is(probe.before, 1, 1, true));
    CHECK(result_is(mm1_session_edit(&session, a), MM1_BAD_INTENT, 1, 2, 2, false));
    CHECK(probe.calls == 3);
    const mm1_edit same_value = {main_route, 7, 2, false};
    CHECK(result_is(mm1_session_edit(&session, same_value), MM1_APPLIED, 7, 7, 3, false));
    CHECK(probe.calls == 4 && state_is(probe.before, 2, 2, false));
    CHECK(state_is(mm1_session_read(&session), 7, 3, false));

    /* White-box seed for the revision guard; in normal operation intent
       space cannot outlast revision space after UINT32_MAX commits. */
    session.committed.rev = UINT32_MAX - 1;
    const mm1_edit edge = {main_route, 8, UINT32_MAX - 1, true};
    const mm1_edit exhausted = {main_route, 9, UINT32_MAX, false};
    CHECK(result_is(mm1_session_edit(&session, edge), MM1_APPLIED, 8, 8, UINT32_MAX, true));
    CHECK(result_is(mm1_session_edit(&session, exhausted), MM1_GATE_REFUSED,
                    9, 8, UINT32_MAX, true));
    CHECK(result_is(mm1_session_edit(&session, edge), MM1_APPLIED, 8, 8, UINT32_MAX, true));
    CHECK(probe.calls == 5 && state_is(mm1_session_read(&session), 8, UINT32_MAX, true));

    mm1_session_init(&session, gate);
    CHECK(state_is(mm1_session_read(&session), 0, 0, false));
    CHECK(result_is(mm1_session_edit(&session, a), MM1_APPLIED, 1, 1, 1, true));
    CHECK(probe.calls == 6);

    puts("mm1_session isolated: PASS");
    return 0;
}
