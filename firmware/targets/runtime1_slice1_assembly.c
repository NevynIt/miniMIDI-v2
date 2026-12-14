#include "mm_runtime_base_usb.h"
#include "slice1_assembly.h"

static mm1_send send_note(void *ctx, mm1_handle dst, mm1_note note) {
    mm1_assembly *app = ctx;
    return mm1_device_send(&app->device, dst, note);
}

static bool gate(void *ctx, mm1_addr addr, bool enable) {
    mm1_assembly *app = ctx;
    ++app->gate_calls;
    app->gate_addr = addr;
    app->gate_enable = enable;
    app->gate_result = mm1_router_gate(&app->router, addr, enable);
    return app->gate_result;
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

static bool start_usb(void *ctx) {
    mm1_assembly *app = ctx;
    ++app->usb_starts;
    /* Observe the boundary for the host fixture; Boot owns the decisions. */
    app->phase_at_start = app->boot.state;
    app->route_at_start = mm1_session_read(&app->session);
    const mm1_device_links links = {app, attach, detach, ingest, read_route};
    return mm1_device_init(&app->device, links);
}

mm1_rule mm1_base_main_rule(void) {
    return (mm1_rule){{MM1_BASE, MM1_MAIN},
                      {MM1_BASE, MM1_MUSIC_RX}, {MM1_BASE, MM1_MUSIC_TX}, 12};
}

mm_boot_state mm1_start(mm1_assembly *app, mm1_rule rule) {
    const mm_boot_usb_profile profile = {
        .router = &app->router, .session = &app->session,
        .sink = {app, send_note}, .rule = rule, .gate = {app, gate},
        .usb_ctx = app, .start_usb = start_usb
    };
    return mm_boot_start_base_usb(&app->boot, &profile);
}

enum {
    DEVICE_ENTER = 1, DEVICE_RETURN, ROUTER_ENTER, ROUTER_RETURN
};

static void mark(mm1_assembly *app, unsigned event) {
    if (app->step_marks < 4) app->step_trace = (app->step_trace << 4) | event;
    /* A fifth mark is an error; don't shift it into the four expected marks. */
    if (app->step_marks < 5) ++app->step_marks;
}

static void service_device(void *ctx) {
    mm1_assembly *app = ctx;
    ++app->usb_services;
    mark(app, DEVICE_ENTER);
    mm1_device_service(&app->device);
    mark(app, DEVICE_RETURN);
}

static void retry_router(void *ctx) {
    mm1_assembly *app = ctx;
    ++app->router_retries;
    mark(app, ROUTER_ENTER);
    (void)mm1_router_retry(&app->router);
    mark(app, ROUTER_RETURN);
}

bool mm1_tick(mm1_assembly *app) {
    const mm_boot_state state = app->boot.state;
    app->step_trace = 0;
    app->step_marks = 0;
    ++app->step_attempts;
    mm_runtime_base_usb_step(state, app, service_device, retry_router);

    /* This assertion observes the returned step. It never schedules a call. */
    const bool ready = state == MM_BOOT_READY;
    const bool correct = ready ? app->step_marks == 4 && app->step_trace == 0x1234u
                               : app->step_marks == 0;
    if (!correct && !app->first_bad_step) {
        app->first_bad_step = app->step_attempts;
        app->first_bad_marks = app->step_marks;
        app->first_bad_trace = app->step_trace;
        app->first_bad_state = state;
    }
    if (!correct) return false;
    if (ready) ++app->ready_checked;
    else ++app->nonready_checked;
    return app->first_bad_step == 0;
}
