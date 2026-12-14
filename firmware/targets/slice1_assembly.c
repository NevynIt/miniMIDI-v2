#include "slice1_assembly.h"

static mm1_send send_note(void *ctx, mm1_handle dst, mm1_note note) {
    mm1_assembly *app = ctx;
    return mm1_device_send(&app->device, dst, note);
}

static bool gate(void *ctx, mm1_addr addr, bool enable) {
    mm1_assembly *app = ctx;
    return mm1_router_gate(&app->router, addr, enable);
}

static bool attach(void *ctx, mm1_handle h) {
    mm1_assembly *app = ctx;
    return mm1_router_attach(&app->router, h);
}

static mm1_flow detach(void *ctx, mm1_handle h) {
    mm1_assembly *app = ctx;
    return mm1_router_detach(&app->router, h);
}

static mm1_flow ingest(void *ctx, mm1_event event) {
    mm1_assembly *app = ctx;
    return mm1_router_ingest(&app->router, event);
}

static mm1_state read_route(void *ctx) {
    mm1_assembly *app = ctx;
    return mm1_session_read(&app->session);
}

static bool enabled_main(mm1_state state) {
    return state.addr.node == MM1_BASE && state.addr.route == MM1_MAIN &&
           state.intent == 1 && state.rev == 1 && state.enabled;
}

bool mm1_boot(mm1_assembly *app) {
    const mm1_addr main_route = { MM1_BASE, MM1_MAIN };
    const mm1_rule rule = { main_route, { MM1_BASE, MM1_MUSIC_RX },
                                       { MM1_BASE, MM1_MUSIC_TX }, 12 };
    const mm1_edit edit = { main_route, 1, 0, true };

    mm1_router_init(&app->router, (mm1_sink) { app, send_note });
    if (!mm1_router_define(&app->router, rule)) return false;
    mm1_session_init(&app->session, (mm1_gate) { app, gate });
    const mm1_result result = mm1_session_edit(&app->session, edit);
    if (result.code != MM1_APPLIED || result.request_intent != 1 ||
        !enabled_main(result.committed) || !enabled_main(read_route(app))) return false;

    const mm1_device_links links = { app, attach, detach, ingest, read_route };
    return mm1_device_init(&app->device, links);
}

void mm1_tick(mm1_assembly *app) {
    mm1_device_service(&app->device);
    (void)mm1_router_retry(&app->router);
}
